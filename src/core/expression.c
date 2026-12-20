#include "expression.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_err(char *err_buf, size_t err_cap, const char *msg) {
    if (err_buf && err_cap > 0) {
        snprintf(err_buf, err_cap, "%s", msg ? msg : "");
    }
}

static bool is_valid_operand_token(const char *tok) {
    size_t i;
    if (!tok || tok[0] == '\0') {
        return false;
    }
    for (i = 0; tok[i] != '\0'; ++i) {
        unsigned char ch = (unsigned char)tok[i];
        if (!isalnum(ch) && ch != '_' && ch != '-') {
            return false;
        }
    }
    return true;
}

static ExprNode *alloc_node(ExprNodeType type, const char *token,
                            ExprNode *left, ExprNode *right) {
    ExprNode *node = (ExprNode *)malloc(sizeof(ExprNode));
    if (!node) {
        return NULL;
    }
    node->type = type;
    snprintf(node->token, MM_EXPR_TOKEN_MAX, "%s", token);
    node->left = left;
    node->right = right;
    return node;
}

static void free_node_stack(ExprNode **stack, int top) {
    int i;
    for (i = 0; i <= top; ++i) {
        expr_free(stack[i]);
        stack[i] = NULL;
    }
}

ExprStatus expr_build_from_postfix(const char *postfix, ExprNode **root_out,
                                   char *err_buf, size_t err_cap) {
    ExprNode *stack[MM_EXPR_STACK_MAX];
    int top = -1;
    const char *p;
    int token_count = 0;

    if (!root_out) {
        set_err(err_buf, err_cap, "Output root pointer is NULL.");
        return EXPR_ERR_NULL;
    }
    *root_out = NULL;

    if (!postfix) {
        set_err(err_buf, err_cap, "Postfix expression string is NULL.");
        return EXPR_ERR_NULL;
    }

    p = postfix;
    while (*p != '\0') {
        char tok[MM_EXPR_TOKEN_MAX];
        size_t len = 0;

        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }

        while (*p != '\0' && !isspace((unsigned char)*p)) {
            if (len + 1 >= MM_EXPR_TOKEN_MAX) {
                free_node_stack(stack, top);
                set_err(err_buf, err_cap, "Expression token exceeds maximum length.");
                return EXPR_ERR_INVALID_TOKEN;
            }
            tok[len++] = *p;
            p++;
        }
        tok[len] = '\0';
        token_count++;

        if (strcmp(tok, "AND") == 0 || strcmp(tok, "OR") == 0) {
            ExprNodeType op_type = (strcmp(tok, "AND") == 0) ? EXPR_NODE_AND : EXPR_NODE_OR;
            ExprNode *right;
            ExprNode *left;
            ExprNode *op_node;

            if (top < 1) {
                free_node_stack(stack, top);
                set_err(err_buf, err_cap,
                        "Malformed postfix expression: operator requires two operands (stack underflow).");
                return EXPR_ERR_UNDERFLOW;
            }
            /* Pop right child first, then left child. */
            right = stack[top--];
            left = stack[top--];
            op_node = alloc_node(op_type, tok, left, right);
            if (!op_node) {
                expr_free(left);
                expr_free(right);
                free_node_stack(stack, top);
                set_err(err_buf, err_cap, "Memory allocation failed for expression operator node.");
                return EXPR_ERR_ALLOC;
            }
            stack[++top] = op_node;
        } else {
            ExprNode *leaf;
            if (!is_valid_operand_token(tok)) {
                free_node_stack(stack, top);
                set_err(err_buf, err_cap, "Malformed postfix expression: invalid token.");
                return EXPR_ERR_INVALID_TOKEN;
            }
            if (top >= MM_EXPR_STACK_MAX - 1) {
                free_node_stack(stack, top);
                set_err(err_buf, err_cap, "Expression stack overflow while building tree.");
                return EXPR_ERR_STACK_OVERFLOW;
            }
            leaf = alloc_node(EXPR_NODE_OPERAND, tok, NULL, NULL);
            if (!leaf) {
                free_node_stack(stack, top);
                set_err(err_buf, err_cap, "Memory allocation failed for expression leaf node.");
                return EXPR_ERR_ALLOC;
            }
            stack[++top] = leaf;
        }
    }

    if (token_count == 0 || top < 0) {
        set_err(err_buf, err_cap, "Postfix expression is empty.");
        return EXPR_ERR_EMPTY;
    }

    if (top != 0) {
        free_node_stack(stack, top);
        set_err(err_buf, err_cap,
                "Malformed postfix expression: leftover uncombined operands/subtrees.");
        return EXPR_ERR_LEFTOVER_ROOTS;
    }

    *root_out = stack[0];
    set_err(err_buf, err_cap, "OK");
    return EXPR_OK;
}

void expr_free(ExprNode *root) {
    if (!root) {
        return;
    }
    expr_free(root->left);
    expr_free(root->right);
    free(root);
}

static bool eval_postorder_rec(const ExprNode *node, const char *path,
                               ExprOperandLookupFn lookup_fn,
                               void *ctx, ExprEvalTrace *trace_out) {
    bool result = false;

    if (!node) {
        return false;
    }

    if (node->type == EXPR_NODE_OPERAND) {
        result = lookup_fn ? lookup_fn(node->token, ctx) : false;
    } else {
        char left_path[MM_EXPR_TOKEN_MAX];
        char right_path[MM_EXPR_TOKEN_MAX];
        bool left_val;
        bool right_val;
        snprintf(left_path, sizeof(left_path), "%sL", path ? path : "R");
        snprintf(right_path, sizeof(right_path), "%sR", path ? path : "R");
        /* Postorder traversal: evaluate left subtree, then right subtree, then current operator. */
        left_val = eval_postorder_rec(node->left, left_path, lookup_fn, ctx, trace_out);
        right_val = eval_postorder_rec(node->right, right_path, lookup_fn, ctx, trace_out);
        if (node->type == EXPR_NODE_AND) {
            result = left_val && right_val;
        } else {
            result = left_val || right_val;
        }
    }

    if (trace_out && trace_out->step_count < MM_EXPR_TRACE_MAX) {
        ExprEvalStep *step = &trace_out->steps[trace_out->step_count];
        snprintf(step->token, MM_EXPR_TOKEN_MAX, "%s", node->token);
        snprintf(step->node_path, MM_EXPR_TOKEN_MAX, "%s", path ? path : "R");
        step->type = node->type;
        step->value = result;
        trace_out->step_count++;
    }

    return result;
}

bool expr_evaluate_postorder(const ExprNode *root, ExprOperandLookupFn lookup_fn,
                             void *ctx, ExprEvalTrace *trace_out) {
    bool res;
    if (trace_out) {
        trace_out->step_count = 0;
        trace_out->final_result = false;
    }
    if (!root) {
        return false;
    }
    res = eval_postorder_rec(root, "R", lookup_fn, ctx, trace_out);
    if (trace_out) {
        trace_out->final_result = res;
    }
    return res;
}

void expr_trace_postfix_build(const char *postfix, ExprBuildTrace *trace_out) {
    char stack[MM_EXPR_STACK_MAX][64];
    int top = -1;
    const char *p;

    if (!trace_out) {
        return;
    }
    memset(trace_out, 0, sizeof(*trace_out));
    if (!postfix) {
        return;
    }

    p = postfix;
    while (*p != '\0') {
        char tok[MM_EXPR_TOKEN_MAX];
        size_t len = 0;
        ExprBuildStep *bs;
        int i;

        while (*p != '\0' && isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        while (*p != '\0' && !isspace((unsigned char)*p) && len + 1 < MM_EXPR_TOKEN_MAX) {
            tok[len++] = *p++;
        }
        tok[len] = '\0';

        if (strcmp(tok, "AND") == 0 || strcmp(tok, "OR") == 0) {
            char right_s[64], left_s[64], combined[64];
            if (top < 1) {
                return;
            }
            snprintf(right_s, sizeof(right_s), "%s", stack[top--]);
            snprintf(left_s, sizeof(left_s), "%s", stack[top--]);
            snprintf(combined, sizeof(combined), "(%.24s %s %.24s)", left_s, tok, right_s);
            snprintf(stack[++top], sizeof(stack[top]), "%s", combined);

            if (trace_out->step_count < MM_EXPR_TRACE_MAX) {
                bs = &trace_out->steps[trace_out->step_count++];
                snprintf(bs->token, sizeof(bs->token), "%s", tok);
                bs->is_operator = true;
                snprintf(bs->action, sizeof(bs->action), "POP_COMBINE_PUSH");
                bs->stack_size = top + 1;
                for (i = 0; i <= top; ++i) {
                    snprintf(bs->stack_items[i], sizeof(bs->stack_items[i]), "%s", stack[i]);
                }
                snprintf(bs->note, sizeof(bs->note),
                         "Popped right='%s', left='%s'; pushed subtree %s", right_s, left_s, combined);
            }
        } else {
            if (top >= MM_EXPR_STACK_MAX - 1) {
                return;
            }
            snprintf(stack[++top], sizeof(stack[top]), "%s", tok);
            if (trace_out->step_count < MM_EXPR_TRACE_MAX) {
                bs = &trace_out->steps[trace_out->step_count++];
                snprintf(bs->token, sizeof(bs->token), "%s", tok);
                bs->is_operator = false;
                snprintf(bs->action, sizeof(bs->action), "PUSH_OPERAND");
                bs->stack_size = top + 1;
                for (i = 0; i <= top; ++i) {
                    snprintf(bs->stack_items[i], sizeof(bs->stack_items[i]), "%s", stack[i]);
                }
                snprintf(bs->note, sizeof(bs->note),
                         "Pushed operand leaf '%s' onto builder stack.", tok);
            }
        }
    }
    trace_out->valid = (top == 0);
}

int expr_count_nodes(const ExprNode *root) {
    if (!root) {
        return 0;
    }
    return 1 + expr_count_nodes(root->left) + expr_count_nodes(root->right);
}

static void format_tree_rec(const ExprNode *node, int depth, bool is_right,
                            char *buf, size_t buf_cap, size_t *pos) {
    int i;
    int written;

    if (!node || !buf || !pos || *pos + 1 >= buf_cap) {
        return;
    }

    if (node->right) {
        format_tree_rec(node->right, depth + 1, true, buf, buf_cap, pos);
    }

    for (i = 0; i < depth; ++i) {
        if (*pos + 4 < buf_cap) {
            written = snprintf(buf + *pos, buf_cap - *pos, "    ");
            if (written > 0) {
                *pos += (size_t)written;
            }
        }
    }

    if (depth == 0) {
        written = snprintf(buf + *pos, buf_cap - *pos, "[%s]\n", node->token);
    } else {
        written = snprintf(buf + *pos, buf_cap - *pos, "%s[%s]\n",
                           is_right ? "/-- " : "\\-- ", node->token);
    }
    if (written > 0) {
        size_t adv = (size_t)written;
        if (*pos + adv >= buf_cap) {
            *pos = buf_cap - 1;
        } else {
            *pos += adv;
        }
    }

    if (node->left) {
        format_tree_rec(node->left, depth + 1, false, buf, buf_cap, pos);
    }
}

void expr_format_tree(const ExprNode *root, char *buf, size_t buf_cap) {
    size_t pos = 0;
    if (!buf || buf_cap == 0) {
        return;
    }
    buf[0] = '\0';
    if (!root) {
        snprintf(buf, buf_cap, "(empty tree)\n");
        return;
    }
    format_tree_rec(root, 0, false, buf, buf_cap, &pos);
}

const char *expr_status_string(ExprStatus status) {
    switch (status) {
        case EXPR_OK:                 return "OK";
        case EXPR_ERR_NULL:           return "Null expression argument";
        case EXPR_ERR_EMPTY:          return "Empty postfix expression";
        case EXPR_ERR_UNDERFLOW:      return "Stack underflow (missing operand)";
        case EXPR_ERR_LEFTOVER_ROOTS: return "Leftover roots (missing operator)";
        case EXPR_ERR_INVALID_TOKEN:  return "Invalid token in expression";
        case EXPR_ERR_STACK_OVERFLOW: return "Expression stack overflow";
        case EXPR_ERR_ALLOC:          return "Memory allocation failure";
        default:                      return "Unknown expression error";
    }
}
