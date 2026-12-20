#ifndef MYSTERYMESH_EXPRESSION_H
#define MYSTERYMESH_EXPRESSION_H

#include <stdbool.h>
#include <stddef.h>

#define MM_EXPR_TOKEN_MAX 32
#define MM_EXPR_STACK_MAX 64
#define MM_EXPR_TRACE_MAX 64

typedef enum ExprNodeType {
    EXPR_NODE_OPERAND = 0,
    EXPR_NODE_AND = 1,
    EXPR_NODE_OR = 2
} ExprNodeType;

typedef enum ExprStatus {
    EXPR_OK = 0,
    EXPR_ERR_NULL = -1,
    EXPR_ERR_EMPTY = -2,
    EXPR_ERR_UNDERFLOW = -3,
    EXPR_ERR_LEFTOVER_ROOTS = -4,
    EXPR_ERR_INVALID_TOKEN = -5,
    EXPR_ERR_STACK_OVERFLOW = -6,
    EXPR_ERR_ALLOC = -7
} ExprStatus;

typedef struct ExprNode {
    ExprNodeType type;
    char token[MM_EXPR_TOKEN_MAX];
    struct ExprNode *left;
    struct ExprNode *right;
} ExprNode;

typedef struct ExprEvalStep {
    char token[MM_EXPR_TOKEN_MAX];
    char node_path[MM_EXPR_TOKEN_MAX];
    ExprNodeType type;
    bool value;
} ExprEvalStep;

typedef struct ExprEvalTrace {
    ExprEvalStep steps[MM_EXPR_TRACE_MAX];
    int step_count;
    bool final_result;
} ExprEvalTrace;

typedef struct ExprBuildStep {
    char token[MM_EXPR_TOKEN_MAX];
    bool is_operator;
    char action[32];
    char stack_items[MM_EXPR_STACK_MAX][64];
    int stack_size;
    char note[128];
} ExprBuildStep;

typedef struct ExprBuildTrace {
    ExprBuildStep steps[MM_EXPR_TRACE_MAX];
    int step_count;
    bool valid;
} ExprBuildTrace;

typedef bool (*ExprOperandLookupFn)(const char *token, void *ctx);

ExprStatus expr_build_from_postfix(const char *postfix, ExprNode **root_out,
                                   char *err_buf, size_t err_cap);
void expr_trace_postfix_build(const char *postfix, ExprBuildTrace *trace_out);
void expr_free(ExprNode *root);

bool expr_evaluate_postorder(const ExprNode *root, ExprOperandLookupFn lookup_fn,
                             void *ctx, ExprEvalTrace *trace_out);

int expr_count_nodes(const ExprNode *root);
void expr_format_tree(const ExprNode *root, char *buf, size_t buf_cap);
const char *expr_status_string(ExprStatus status);

#endif /* MYSTERYMESH_EXPRESSION_H */
