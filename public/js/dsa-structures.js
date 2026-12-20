/* DSA Lab Core Structures: Hash Table, History Stack, Binary Expression Tree, Candidate Intersection. */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import {
  bindControlsBar,
  buildAcademicPanelHtml,
  buildControlsBarHtml,
  buildExecutionHistoryHtml,
  createAnimState,
  stopAnimationTimer,
} from "./dsa-player.js?v=5d";
import { escapeHtml } from "./utils.js?v=5d";

let hashAnim = createAnimState(0);
let exprAnim = createAnimState(0);
let candAnim = createAnimState(0);
let selectedExprLeafId = null;

/* Isolated Stack Sandbox purely for classroom push/pop/overflow/underflow demonstrations */
const stackSandbox = {
  capacity: 4,
  items: [],
  counter: 1,
  lastMsg: "Isolated practice stack ready (Cap = 4). Does not affect real case state.",
};

/* ==================== 4. HASH TABLE & DOUBLE HASHING ==================== */
export async function renderHashModule(root, extraHooks = {}) {
  stopAnimationTimer();
  const data = await api.getHashTable(appState.dsaData.hashQuery || "");
  appState.dsaData.hash = data;

  const trace = data.probe_trace || data.last_trace || null;
  const seq = trace?.probe_sequence || [];
  if (appState.dsaData.hashQuery && trace) {
    if (hashAnim.totalSteps !== seq.length) {
      hashAnim = createAnimState(seq.length);
    }
  } else if (hashAnim.totalSteps !== seq.length) {
    hashAnim = createAnimState(seq.length);
  }

  const paintHashUi = () => {
    const hData = appState.dsaData.hash;
    const tr = hData?.probe_trace || hData?.last_trace || null;
    const probeSeq = tr?.probe_sequence || [];
    const cap = hData?.capacity || 59;
    const loadPct = ((hData?.load_factor || 0) * 100).toFixed(1);
    const activeProbeSlot = hashAnim.stepIndex >= 0 ? probeSeq[hashAnim.stepIndex] : -1;
    const visitedProbes = new Set(probeSeq.slice(0, Math.max(0, hashAnim.stepIndex + 1)));

    let explain = "Enter a case ID (e.g. C01, S03, ACT_ARCHIVE_DRAWER) or trigger Show Collision Example.";
    if (tr && hashAnim.stepIndex >= 0) {
      const i = hashAnim.stepIndex;
      const rawCalc = `(${tr.h1} + ${i} * ${tr.h2}) mod ${tr.capacity} = ${activeProbeSlot}`;
      const isLast = i === probeSeq.length - 1;
      explain = `Probe i=${i}: h(k,${i}) = ${rawCalc}` +
        (isLast
          ? (tr.hit ? ` -> HIT (${tr.found_kind}, ${tr.collisions} collisions)` : ` -> MISS (empty slot / key absent, ${tr.collisions} collisions)`)
          : " -> Slot occupied by different key (COLLISION); advance by +h2");
    }

    const histLines = probeSeq.map((slot, i) =>
      `i=${i}: h("${tr.key}", ${i}) = (${tr.h1} + ${i}*${tr.h2}) mod ${tr.capacity} -> slot [${slot}]` +
      (i < probeSeq.length - 1 ? " (Collision)" : tr.hit ? " (HIT)" : " (MISS)")
    );

    const colExamples = hData?.collision_examples || [];

    root.innerHTML = `
      <div class="dsa-module-head">
        <div>
          <h2 class="dsa-module-title">Hash Table with Open Addressing &amp; Double Hashing</h2>
          <p class="setting-desc">Live inspection of C <code>HashTable</code> prime slots, load factor, and <code>h(k,i) = (h1(k) + i * h2(k)) mod M</code> from <code>GET /api/dsa/hash</code>.</p>
        </div>
        <div class="dsa-kpi-row">
          <div class="dsa-kpi"><span>Prime Capacity (M)</span><strong>${cap}</strong></div>
          <div class="dsa-kpi"><span>Occupied (N)</span><strong>${hData?.count ?? 0}</strong></div>
          <div class="dsa-kpi"><span>Load Factor (&alpha;)</span><strong>${loadPct}%</strong></div>
          <div class="dsa-kpi"><span>Real Colliding Keys</span><strong>${colExamples.length}</strong></div>
        </div>
      </div>

      <div class="dsa-param-bar">
        <label class="hyp-field" style="flex:1 1 200px;min-width:0;max-width:100%;">
          <span>Lookup Key</span>
          <input id="hash-key-input" class="nb-input" style="padding-left:12px;width:100%;min-width:0;" type="text" value="${escapeHtml(appState.dsaData.hashQuery || tr?.key || "")}" placeholder="e.g., C05, S03, ACT_ARCHIVE_DRAWER, UNKNOWN_KEY" />
        </label>
        <button type="button" class="btn btn-primary btn-compact" id="btn-hash-lookup" style="align-self:flex-end;">Lookup Key</button>
        <button type="button" class="btn btn-secondary btn-compact" id="btn-hash-collision" style="align-self:flex-end;white-space:normal;overflow-wrap:anywhere;max-width:100%;text-align:center;" ${colExamples.length === 0 ? "disabled" : ""}>
          Show Collision Example${colExamples.length ? ` (${escapeHtml(colExamples[0].key)})` : ""}
        </button>
      </div>

      ${
        tr
          ? `<div class="hash-trace-summary">
               <span>Key: <strong>${escapeHtml(tr.key)}</strong></span>
               <span>Capacity: <strong>${tr.capacity}</strong></span>
               <span>h1: <strong>${tr.h1}</strong></span>
               <span>h2: <strong>${tr.h2}</strong></span>
               <span>Probes: <strong>${probeSeq.join(" -> ")}</strong></span>
               <span>Collisions: <strong>${tr.collisions}</strong></span>
               <span class="meta-stamp ${tr.hit ? "meta-stamp--emerald" : "meta-stamp--wine"}">${tr.hit ? `HIT (${escapeHtml(tr.found_kind)})` : "UNSUCCESSFUL"}</span>
             </div>`
          : ""
      }

      ${buildControlsBarHtml("hash", hashAnim, explain)}

      <div class="dsa-split-grid">
        <div class="shell-panel">
          <h3 class="shell-panel-title">Indexed Hash Table Array (0 &ndash; ${cap - 1})</h3>
          <div class="hash-slot-grid">
            ${(hData?.slots || [])
              .map((sl) => {
                const isActive = sl.slot === activeProbeSlot;
                const isHitActive = isActive && hashAnim.stepIndex === probeSeq.length - 1 && tr?.hit;
                const wasProbed = visitedProbes.has(sl.slot);
                return `
                  <div class="hash-cell state-${escapeHtml(sl.state.toLowerCase())} ${wasProbed ? "is-probed" : ""} ${isActive ? "is-active-probe" : ""} ${isHitActive ? "is-hit-probe" : ""}">
                    <div class="hash-cell-idx">[${sl.slot}]</div>
                    <div class="hash-cell-key">${sl.state === "OCCUPIED" ? escapeHtml(sl.key) : escapeHtml(sl.state)}</div>
                    <div class="hash-cell-kind">${sl.state === "OCCUPIED" ? escapeHtml(sl.kind) : "&mdash;"}</div>
                  </div>`;
              })
              .join("")}
          </div>
        </div>

        <div class="dsa-side-col">
          <div class="shell-panel">
            <h3 class="shell-panel-title">Probe Step History</h3>
            ${buildExecutionHistoryHtml(histLines, hashAnim.stepIndex)}
          </div>
          ${buildAcademicPanelHtml({
            title: "Double Hashing Lookup",
            cFunction: "hash.c · hash_table_lookup",
            coreTime: "O(1) avg (load <= 0.5), O(M) worst",
            coreSpace: "O(M) prime table array",
            traceOverhead: "O(probes) fixed HashProbeTrace buffer",
            inputSummary: `M=${cap}, N=${hData?.count ?? 0}`,
            opCountLabel: tr ? `Probes=${tr.total_probes}, Collisions=${tr.collisions}` : "",
            activeLine: tr ? (hashAnim.stepIndex < probeSeq.length - 1 ? 3 : 4) : -1,
            pseudocode: [
              "h1 = hash_primary(key, M);",
              "h2 = 1 + (hash_djb2(key) % (M - 1));",
              "for (i = 0; i < M; ++i) {",
              "  idx = (h1 + i * h2) % M; // collision if key != slot.key",
              "  if (slot.state == EMPTY) return MISS; if match return HIT;",
              "}",
            ],
          })}
        </div>
      </div>`;

    document.getElementById("btn-hash-lookup")?.addEventListener("click", async () => {
      stopAnimationTimer();
      const val = document.getElementById("hash-key-input")?.value?.trim() || "";
      if (!val) {
        return;
      }
      appState.dsaData.hashQuery = val;
      const updated = await api.getHashTable(val);
      appState.dsaData.hash = updated;
      hashAnim = createAnimState(updated.probe_trace?.probe_sequence?.length || 0);
      paintHashUi();
    });

    document.getElementById("btn-hash-collision")?.addEventListener("click", async () => {
      if (!colExamples.length) {
        return;
      }
      stopAnimationTimer();
      const targetKey = colExamples[0].key;
      appState.dsaData.hashQuery = targetKey;
      const updated = await api.getHashTable(targetKey);
      appState.dsaData.hash = updated;
      hashAnim = createAnimState(updated.probe_trace?.probe_sequence?.length || 0);
      paintHashUi();
    });

    bindControlsBar("hash", hashAnim, paintHashUi, extraHooks);
  };

  paintHashUi();
}

/* ==================== 5. INVESTIGATION HISTORY STACK ==================== */
export async function renderStackModule(root, onRefreshApp) {
  stopAnimationTimer();
  const [stk, cand] = await Promise.all([api.getStack(), api.getCandidates()]);
  appState.dsaData.stack = stk;
  appState.dsaData.candidates = cand;

  const solved = Boolean(appState.gameState?.solved);
  const items = stk?.items || [];

  root.innerHTML = `
    <div class="dsa-module-head">
      <div>
        <h2 class="dsa-module-title">Investigation History Stack (LIFO Undo)</h2>
        <p class="setting-desc">Live inspection of C <code>HistoryStack</code> from <code>GET /api/dsa/stack</code>. Pushing/Popping links triggers synchronized graph and candidate recalculation.</p>
      </div>
      <div class="dsa-kpi-row">
        <div class="dsa-kpi"><span>TOP Index</span><strong>${stk?.top ?? -1}</strong></div>
        <div class="dsa-kpi"><span>Current Size</span><strong>${stk?.size ?? 0}</strong></div>
        <div class="dsa-kpi"><span>Capacity</span><strong>${stk?.capacity ?? 32}</strong></div>
        <div class="dsa-kpi"><span>Candidates Left</span><strong>${cand?.remaining_count ?? 4}</strong></div>
      </div>
    </div>

    <div class="dsa-split-grid">
      <div class="shell-panel">
        <div class="nb-finding-head">
          <h3 class="shell-panel-title" style="margin:0;">Real Investigation History Stack</h3>
          ${
            !solved
              ? `<button type="button" class="btn btn-wine btn-compact" id="btn-stack-real-undo" ${items.length === 0 ? "disabled" : ""}>
                   Pop Top Link (Undo)
                 </button>`
              : `<span class="meta-stamp meta-stamp--emerald">Locked (Solved)</span>`
          }
        </div>
        <div id="stack-real-feedback" class="present-feedback" hidden></div>

        <div class="stack-column">
          ${
            items.length
              ? items
                  .slice()
                  .reverse()
                  .map((it, revIdx) => {
                    const realIdx = items.length - 1 - revIdx;
                    const isTop = realIdx === items.length - 1;
                    return `
                      <div class="stack-frame ${isTop ? "is-top" : ""}">
                        <div class="stack-frame-left">
                          <span class="ev-id-pill">[${realIdx}] Link ${escapeHtml(it.link_id)}</span>
                          <strong>${escapeHtml(it.evidence_a_id)} &harr; ${escapeHtml(it.evidence_b_id)}</strong>
                          <span class="meta-stamp">${escapeHtml(it.relation)}</span>
                        </div>
                        ${isTop ? `<span class="stack-top-arrow">&larr; TOP</span>` : ""}
                      </div>`;
                  })
                  .join("")
              : `<div class="nb-empty">Stack Underflow / Empty (top = -1). Connect evidence on the Evidence Board to observe PUSH operations.</div>`
          }
        </div>
      </div>

      <div class="dsa-side-col">
        <div class="shell-panel">
          <h3 class="shell-panel-title">Isolated Practice Stack Sandbox (Cap = 4)</h3>
          <p class="setting-desc">${escapeHtml(stackSandbox.lastMsg)}</p>
          <div class="dsa-player-btns" style="margin:10px 0;">
            <button type="button" class="btn btn-secondary btn-compact" id="btn-sb-push">Push Sample Link</button>
            <button type="button" class="btn btn-ghost btn-compact" id="btn-sb-pop">Pop Top</button>
            <button type="button" class="btn btn-ghost btn-compact" id="btn-sb-clear">Clear</button>
          </div>
          <div class="stack-column">
            ${
              stackSandbox.items.length
                ? stackSandbox.items
                    .slice()
                    .reverse()
                    .map((val, revI) => `<div class="stack-frame ${revI === 0 ? "is-top" : ""}"><span>[${stackSandbox.items.length - 1 - revI}] ${escapeHtml(val)}</span>${revI === 0 ? `<span class="stack-top-arrow">&larr; TOP</span>` : ""}</div>`)
                    .join("")
                : `<div class="setting-desc">Empty (top = -1)</div>`
            }
          </div>
        </div>

        ${buildAcademicPanelHtml({
          title: "Bounded LIFO Stack",
          cFunction: "stack.c · stack_push / stack_pop",
          coreTime: "O(1) Push / Pop",
          coreSpace: "O(C) bounded array",
          traceOverhead: "None (Undo rebuilds graph in O(V+E))",
          inputSummary: `Size=${stk?.size ?? 0} / Cap=${stk?.capacity ?? 32}`,
          pseudocode: [
            "if (top >= capacity - 1) return OVERFLOW;",
            "items[++top] = new_link_entry;",
            "// Undo:",
            "if (top < 0) return UNDERFLOW;",
            "popped = items[top--]; recompute_candidates();",
          ],
        })}
      </div>
    </div>`;

  document.getElementById("btn-stack-real-undo")?.addEventListener("click", async () => {
    try {
      const res = await api.undoConnection();
      if (onRefreshApp) {
        await onRefreshApp();
      }
      await renderStackModule(root, onRefreshApp);
      const fb = document.getElementById("stack-real-feedback");
      if (fb) {
        fb.textContent = res.message;
        fb.hidden = false;
      }
    } catch (err) {
      const fb = document.getElementById("stack-real-feedback");
      if (fb) {
        fb.textContent = err.message;
        fb.hidden = false;
      }
    }
  });

  document.getElementById("btn-sb-push")?.addEventListener("click", () => {
    if (stackSandbox.items.length >= stackSandbox.capacity) {
      stackSandbox.lastMsg = "STACK_ERR_OVERFLOW: Cannot push beyond capacity 4!";
    } else {
      stackSandbox.items.push(`DEMO_${stackSandbox.counter++}`);
      stackSandbox.lastMsg = `Pushed item at index ${stackSandbox.items.length - 1}.`;
    }
    renderStackModule(root, onRefreshApp);
  });

  document.getElementById("btn-sb-pop")?.addEventListener("click", () => {
    if (stackSandbox.items.length === 0) {
      stackSandbox.lastMsg = "STACK_ERR_UNDERFLOW: Stack is empty (top = -1)!";
    } else {
      const popped = stackSandbox.items.pop();
      stackSandbox.lastMsg = `Popped '${popped}' (size=${stackSandbox.items.length}).`;
    }
    renderStackModule(root, onRefreshApp);
  });

  document.getElementById("btn-sb-clear")?.addEventListener("click", () => {
    stackSandbox.items = [];
    stackSandbox.lastMsg = "Practice stack cleared (top = -1).";
    renderStackModule(root, onRefreshApp);
  });
}

/* ==================== 7. BINARY EXPRESSION TREE ==================== */
function layoutBinaryTree(node, depth = 0, x = 280, span = 140, outNodes = [], outEdges = []) {
  if (!node) {
    return;
  }
  const y = 46 + depth * 90;
  outNodes.push({ ...node, x, y, depth });
  if (node.left) {
    const lx = x - span;
    const ly = 46 + (depth + 1) * 90;
    outEdges.push({ x1: x, y1: y, x2: lx, y2: ly });
    layoutBinaryTree(node.left, depth + 1, lx, Math.max(54, span * 0.56), outNodes, outEdges);
  }
  if (node.right) {
    const rx = x + span;
    const ry = 46 + (depth + 1) * 90;
    outEdges.push({ x1: x, y1: y, x2: rx, y2: ry });
    layoutBinaryTree(node.right, depth + 1, rx, Math.max(54, span * 0.56), outNodes, outEdges);
  }
}

export async function renderExpressionModule(root, extraHooks = {}) {
  stopAnimationTimer();
  const data = await api.getExpressionTree();
  appState.dsaData.expr = data;

  const evalSteps = data.evaluation_trace?.steps || [];
  const buildSteps = data.build_steps || [];
  const mode = appState.dsaData.exprMode || "eval";
  const activeSteps = mode === "build" ? buildSteps : evalSteps;
  if (exprAnim.totalSteps !== activeSteps.length) {
    exprAnim = createAnimState(activeSteps.length);
  }

  const paintExprUi = () => {
    const ex = appState.dsaData.expr;
    const isBuild = (appState.dsaData.exprMode || "eval") === "build";
    const steps = isBuild ? (ex.build_steps || []) : (ex.evaluation_trace?.steps || []);
    const curStep = exprAnim.stepIndex >= 0 ? steps[exprAnim.stepIndex] : null;

    const svgNodes = [];
    const svgEdges = [];
    layoutBinaryTree(ex.tree, 0, 280, 130, svgNodes, svgEdges);

    /* Map evaluated paths up to current step */
    const evalMap = {};
    if (!isBuild) {
      for (let i = 0; i <= exprAnim.stepIndex && i < steps.length; i++) {
        evalMap[steps[i].node_path] = steps[i].value;
      }
    }

    const treeSvgHtml = `
      <svg viewBox="0 0 560 300" class="expr-tree-svg" role="img" aria-label="Binary expression tree diagram">
        ${svgEdges
          .map(
            (e) =>
              `<line x1="${e.x1}" y1="${e.y1}" x2="${e.x2}" y2="${e.y2}" stroke="#8A7144" stroke-width="1.8" />`
          )
          .join("")}
        ${svgNodes
          .map((n) => {
            const hasVal = Object.prototype.hasOwnProperty.call(evalMap, n.node_path);
            const val = hasVal ? evalMap[n.node_path] : null;
            const isCurrent = !isBuild && curStep && curStep.node_path === n.node_path;
            const cls = isBuild
              ? "expr-node-neutral"
              : val === true
                ? "expr-node-true"
                : val === false
                  ? "expr-node-false"
                  : "expr-node-neutral";
            const badgeText = hasVal ? (val ? "TRUE" : "FALSE") : (n.type === "OPERAND" ? "LEAF" : "OP");
            return `
              <g class="expr-node-g ${cls} ${isCurrent ? "is-current-expr" : ""}"
                 data-expr-leaf="${n.type === "OPERAND" ? escapeHtml(n.token) : ""}">
                <rect x="${n.x - 42}" y="${n.y - 22}" width="84" height="44" rx="6" />
                <text x="${n.x}" y="${n.y - 2}" text-anchor="middle" class="expr-tok">${escapeHtml(n.token)}</text>
                <text x="${n.x}" y="${n.y + 13}" text-anchor="middle" class="expr-val">${escapeHtml(badgeText)}</text>
              </g>`;
          })
          .join("")}
      </svg>`;

    let explain = "Step through evaluation or postfix stack construction.";
    if (curStep) {
      explain = isBuild
        ? `Token '${curStep.token}' -> ${curStep.note}`
        : `Postorder visit '${curStep.token}' (${curStep.type}, path=${curStep.node_path}) -> evaluates to ${curStep.value ? "TRUE" : "FALSE"}`;
    }

    const histLines = isBuild
      ? steps.map((s) => `[${s.token}] ${s.action} -> stack=[${s.stack.join(", ")}]`)
      : steps.map((s) => `${s.type === "OPERAND" ? "Leaf" : "Op"} '${s.token}' (${s.node_path}) = ${s.value ? "TRUE" : "FALSE"}`);

    const selOp = (ex.operands || []).find((o) => o.id === selectedExprLeafId);

    root.innerHTML = `
      <div class="dsa-module-head">
        <div>
          <h2 class="dsa-module-title">Binary Expression Tree (Formal Proof Engine)</h2>
          <p class="setting-desc">Postfix: <code>${escapeHtml(ex.postfix)}</code> &harr; Infix: <code>(A AND B) AND (C OR D)</code> &middot; Proof Currently: <strong style="color:${ex.satisfied ? "#9BD0A8" : "#F4C3C8"};">${ex.satisfied ? "SATISFIED (TRUE)" : "INCOMPLETE (FALSE)"}</strong></p>
        </div>
        <div class="dsa-speed-group">
          <button type="button" class="dsa-speed-btn ${!isBuild ? "is-active" : ""}" data-expr-mode="eval">Postorder Evaluation</button>
          <button type="button" class="dsa-speed-btn ${isBuild ? "is-active" : ""}" data-expr-mode="build">Postfix Stack Build</button>
        </div>
      </div>

      ${buildControlsBarHtml("expr", exprAnim, explain)}

      <div class="dsa-split-grid">
        <div class="shell-panel">
          <h3 class="shell-panel-title">${isBuild ? "Postfix Parser Stack & Resulting AST" : "Postorder Tree Evaluation (Left -> Right -> Root)"}</h3>
          ${treeSvgHtml}
          ${
            isBuild && curStep
              ? `<div class="stack-column" style="margin-top:12px;">
                   <div class="dsa-comp-label">Builder Stack Snapshot After Token '${escapeHtml(curStep.token)}'</div>
                   ${curStep.stack.slice().reverse().map((s) => `<div class="stack-frame">${escapeHtml(s)}</div>`).join("")}
                 </div>`
              : `<p class="setting-desc" style="margin:6px 0 0;">Click any operand leaf node (A, B, C, D) in the tree to inspect what record pair it represents.</p>`
          }
          ${
            selOp
              ? `<div class="loc-notice" style="margin-top:10px;">
                   <span><strong>Leaf ${escapeHtml(selOp.id)}</strong> (${selOp.active ? "TRUE / Validated" : "FALSE / Missing"}): ${escapeHtml(selOp.evidence_a_id)} + ${escapeHtml(selOp.evidence_b_id)} (<em>${escapeHtml(selOp.relation)}</em>) &mdash; ${escapeHtml(selOp.consequence)}</span>
                 </div>`
              : ""
          }
        </div>

        <div class="dsa-side-col">
          <div class="shell-panel">
            <h3 class="shell-panel-title">Case Proof Operands</h3>
            <div class="dsa-mini-list">
              ${(ex.operands || [])
                .map(
                  (op) => `
                  <div class="dsa-op-row">
                    <span class="meta-stamp ${op.active ? "meta-stamp--emerald" : ""}">${escapeHtml(op.id)}: ${op.active ? "TRUE" : "FALSE"}</span>
                    <span>${escapeHtml(op.evidence_a_id)} + ${escapeHtml(op.evidence_b_id)} (<em>${escapeHtml(op.relation)}</em>)</span>
                  </div>`
                )
                .join("")}
            </div>
          </div>

          <div class="shell-panel">
            <h3 class="shell-panel-title">${isBuild ? "Build Trace" : "Postorder Execution Trace"}</h3>
            ${buildExecutionHistoryHtml(histLines, exprAnim.stepIndex)}
          </div>

          ${buildAcademicPanelHtml({
            title: "Postfix Expression Tree",
            cFunction: "expression.c · expr_evaluate_postorder",
            coreTime: "O(N) build, O(T) postorder eval",
            coreSpace: "O(T) nodes + O(H) recursion stack",
            traceOverhead: "O(T) fixed ExprEvalTrace buffer",
            inputSummary: `Tree Nodes=${ex.node_count}`,
            activeLine: !isBuild && curStep ? (curStep.type === "OPERAND" ? 1 : 3) : 0,
            pseudocode: [
              "bool eval(node) {",
              "  if (node->type == OPERAND) return link_accepted[node->tok];",
              "  left = eval(node->left); right = eval(node->right);",
              "  return (node->type == AND) ? (left && right) : (left || right);",
              "}",
            ],
          })}
        </div>
      </div>`;

    root.querySelectorAll("[data-expr-mode]").forEach((btn) => {
      btn.addEventListener("click", () => {
        stopAnimationTimer();
        appState.dsaData.exprMode = btn.dataset.exprMode;
        const nextList = appState.dsaData.exprMode === "build" ? buildSteps : evalSteps;
        exprAnim = createAnimState(nextList.length);
        paintExprUi();
      });
    });

    root.querySelectorAll("[data-expr-leaf]").forEach((g) => {
      const leaf = g.dataset.exprLeaf;
      if (leaf) {
        g.style.cursor = "pointer";
        g.addEventListener("click", () => {
          selectedExprLeafId = leaf;
          paintExprUi();
        });
      }
    });

    bindControlsBar("expr", exprAnim, paintExprUi, extraHooks);
  };

  paintExprUi();
}

/* ==================== 8. CANDIDATE SET INTERSECTION MATRIX ==================== */
export async function renderCandidatesModule(root, extraHooks = {}) {
  stopAnimationTimer();
  const data = await api.getCandidates();
  appState.dsaData.candidates = data;

  const steps = data.elimination_steps || [];
  if (candAnim.totalSteps !== steps.length) {
    candAnim = createAnimState(steps.length);
  }

  const paintCandUi = () => {
    const cd = appState.dsaData.candidates;
    const allSuspects = cd.suspects || [];
    const allRules = cd.all_rules || [];
    const eSteps = cd.elimination_steps || [];
    const curStep = candAnim.stepIndex >= 0 ? eSteps[candAnim.stepIndex] : null;

    const currentRemaining = new Set(
      curStep ? curStep.remaining_after : allSuspects.map((s) => s.id)
    );
    const evaluatedRuleIds = new Set(
      eSteps.slice(0, Math.max(0, candAnim.stepIndex + 1)).map((s) => s.link_id)
    );

    const explain = curStep
      ? curStep.constrains_suspects
        ? `Intersect Link [${curStep.link_id}] (${curStep.relation}): Matches [${curStep.rule_matches.join(", ")}] -> Remaining: [${curStep.remaining_after.join(", ")}]`
        : `Link [${curStep.link_id}] is NON-CONSTRAINING (misleading scarf explained away) -> Candidate set unchanged: [${curStep.remaining_after.join(", ")}]`
      : "No active proof links yet — all suspects remain plausible candidates.";

    const histLines = eSteps.map((s) =>
      s.constrains_suspects
        ? `[${s.link_id}] Intersect -> eliminated [${s.eliminated_now.join(", ") || "none"}] -> remaining (${s.remaining_count}): ${s.remaining_after.join(", ")}`
        : `[${s.link_id}] Non-constraining -> preserved ${s.remaining_count} candidates`
    );

    root.innerHTML = `
      <div class="dsa-module-head">
        <div>
          <h2 class="dsa-module-title">Candidate Elimination Matrix (Set Intersection)</h2>
          <p class="setting-desc">No suspicion percentages or hardcoded culprits: suspects remain consistent only if they belong to the intersection of every active constraining evidence condition (<code>GET /api/dsa/candidates</code>).</p>
        </div>
        <div class="dsa-kpi-row">
          <div class="dsa-kpi"><span>Active Conditions</span><strong>${eSteps.length}</strong></div>
          <div class="dsa-kpi"><span>Remaining Candidates</span><strong>${currentRemaining.size} / ${allSuspects.length}</strong></div>
        </div>
      </div>

      ${buildControlsBarHtml("cand", candAnim, explain)}

      <div class="dsa-split-grid">
        <div class="shell-panel" style="overflow-x:auto;">
          <h3 class="shell-panel-title">Suspect &times; Condition Elimination Table</h3>
          <table class="cand-matrix">
            <thead>
              <tr>
                <th>Suspect</th>
                ${allRules
                  .map(
                    (r) => `
                    <th class="${r.active ? "is-rule-active" : "is-rule-inactive"} ${evaluatedRuleIds.has(r.id) ? "is-rule-stepped" : ""}">
                      <div>Link ${escapeHtml(r.id)}</div>
                      <small>${escapeHtml(r.evidence_a_id)}+${escapeHtml(r.evidence_b_id)}</small>
                      <small>${r.active ? (r.constrains_suspects ? "Active" : "Non-Constraining") : "Inactive"}</small>
                    </th>`
                  )
                  .join("")}
                <th>Remaining?</th>
              </tr>
            </thead>
            <tbody>
              ${allSuspects
                .map((s) => {
                  const survives = currentRemaining.has(s.id);
                  return `
                    <tr class="${survives ? "is-survivor" : "is-eliminated"}">
                      <td><strong>${escapeHtml(s.name)}</strong><br/><small>${escapeHtml(s.id)} &middot; ${escapeHtml(s.role)}</small></td>
                      ${allRules
                        .map((r) => {
                          if (!r.constrains_suspects) {
                            return `<td class="cell-neutral" title="Non-constraining explanatory rule">N/A (Context)</td>`;
                          }
                          const matches = (r.matching_suspect_ids || []).includes(s.id);
                          const mutedClass = r.active ? "" : "is-muted-cell";
                          return `<td class="${matches ? "cell-match" : "cell-fail"} ${mutedClass}">${matches ? "Matches" : "Eliminated"}</td>`;
                        })
                        .join("")}
                      <td>
                        <span class="meta-stamp ${survives ? "meta-stamp--emerald" : "meta-stamp--wine"}">
                          ${survives ? "Candidate" : "Eliminated"}
                        </span>
                      </td>
                    </tr>`;
                })
                .join("")}
            </tbody>
          </table>
          <p class="setting-desc" style="margin:12px 0 0;">
            <strong>Alternative Proof Branching:</strong> Links <strong>C</strong> (C05+C06 main roster) and <strong>D</strong> (C05+C07 backup certificate) both establish the LOW voice seal condition (<code>C OR D</code>).
          </p>
        </div>

        <div class="dsa-side-col">
          <div class="shell-panel">
            <h3 class="shell-panel-title">Progressive Intersection Trace</h3>
            ${buildExecutionHistoryHtml(histLines, candAnim.stepIndex)}
          </div>
          ${buildAcademicPanelHtml({
            title: "Boolean SuspectSet Intersection",
            cFunction: "deduction.c · deduction_recompute_candidates",
            coreTime: "O(R * S)",
            coreSpace: "O(S)",
            traceOverhead: "O(active_rules * S) for step snapshots",
            inputSummary: `Rules=${allRules.length}, Suspects=${allSuspects.length}`,
            activeLine: curStep ? (curStep.constrains_suspects ? 2 : 1) : 0,
            pseudocode: [
              "suspect_set_init_all(&candidates, S);",
              "for (r = 0; r < rule_count; ++r) {",
              "  if (accepted[r] && rule[r].constrains_suspects)",
              "    suspect_set_intersect(&candidates, &rule[r].matches);",
              "}",
            ],
          })}
        </div>
      </div>`;

    bindControlsBar("cand", candAnim, paintCandUi, extraHooks);
  };

  paintCandUi();
}
