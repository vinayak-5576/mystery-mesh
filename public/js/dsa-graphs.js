/* DSA Lab Graph Visualisers: Graph Explorer, BFS & Circular Queue, DFS & Components, Adjacency Lists. */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { computeInitialNodePositions } from "./board-layout.js?v=5d";
import {
  bindControlsBar,
  buildAcademicPanelHtml,
  buildControlsBarHtml,
  buildExecutionHistoryHtml,
  createAnimState,
  stopAnimationTimer,
} from "./dsa-player.js?v=5d";
import { escapeHtml } from "./utils.js?v=5d";

let labCy = null;
let bfsAnim = createAnimState(0);
let dfsAnim = createAnimState(0);
let dfsSubMode = "traverse";
let selectedExplorerNodeId = null;

export function destroyLabCy() {
  if (labCy) {
    labCy.destroy();
    labCy = null;
  }
}

const COMP_COLORS = ["#4AA8D8", "#C9A96E", "#6CC08A", "#E07A5F", "#B58CE0", "#E8B84E", "#6EC4D8"];

function mountDsaGraph(container, elements, { onTapNode, fitPad = 24 } = {}) {
  destroyLabCy();
  if (!container || typeof window.cytoscape !== "function") {
    return null;
  }
  labCy = window.cytoscape({
    container,
    elements,
    layout: { name: "preset" },
    minZoom: 0.35,
    maxZoom: 2.0,
    style: [
      {
        selector: "node",
        style: {
          shape: "round-rectangle",
          width: 112,
          height: 44,
          "background-color": "#18202C",
          "border-width": 1.6,
          "border-color": "#8A7144",
          label: "data(label)",
          "text-wrap": "wrap",
          "text-max-width": 102,
          "font-family": "Inter, sans-serif",
          "font-size": 10.5,
          "font-weight": 600,
          color: "#EDE6D8",
          "text-valign": "center",
          "text-halign": "center",
        },
      },
      {
        selector: 'node[type="INCIDENT"]',
        style: {
          "background-color": "#261E16",
          "border-color": "#DFC38D",
          "border-width": 2.2,
        },
      },
      {
        selector: 'node[type="SUSPECT"]',
        style: {
          "background-color": "#142230",
          "border-color": "#5DA8D9",
        },
      },
      {
        selector: "edge",
        style: {
          "line-color": "#736345",
          width: 2.2,
          "curve-style": "bezier",
          label: "data(label)",
          "font-size": 9,
          color: "#C9BFA9",
          "text-background-color": "#0B1018",
          "text-background-opacity": 0.9,
          "text-background-padding": "2px",
        },
      },
      {
        selector: "node.is-queued",
        style: { "background-color": "#3D2B10", "border-color": "#F0A842", "border-width": 2.8, color: "#FFE3B3" },
      },
      {
        selector: "node.is-current",
        style: { "background-color": "#14384B", "border-color": "#5EEAD4", "border-width": 3.5, color: "#FFFFFF" },
      },
      {
        selector: "node.is-visited",
        style: { "background-color": "#153022", "border-color": "#72C892", "border-width": 2.5, color: "#C8F5D8" },
      },
      {
        selector: "node.is-path",
        style: { "background-color": "#453312", "border-color": "#DFC38D", "border-width": 3.6, color: "#FFF6DE" },
      },
      {
        selector: "node.is-stack",
        style: { "background-color": "#3C1A24", "border-color": "#F28B99", "border-width": 3.0 },
      },
      {
        selector: "node.is-isolated",
        style: { "border-style": "dashed", "border-color": "#9BA3AE" },
      },
      {
        selector: "edge.is-path-edge",
        style: { "line-color": "#DFC38D", width: 4.5, color: "#FFF6DE", "z-index": 20 },
      },
      {
        selector: "edge.is-active-edge",
        style: { "line-color": "#5EEAD4", width: 3.6, color: "#CCFBF1", "z-index": 15 },
      },
      {
        selector: ".is-dimmed",
        style: { opacity: 0.2 },
      },
    ],
  });

  if (onTapNode) {
    labCy.on("tap", "node", (ev) => onTapNode(ev.target));
  }
  labCy.fit(undefined, fitPad);
  return labCy;
}

function buildGraphElementsFromApi(graphData, collected) {
  const nodes = graphData?.nodes || [];
  const edges = graphData?.edges || [];
  const positions = computeInitialNodePositions(nodes, collected || []);
  const els = [];

  nodes.forEach((n) => {
    els.push({
      group: "nodes",
      data: {
        id: n.id,
        type: n.type,
        vertexIndex: n.vertex_index,
        label: n.vertex_index !== undefined ? `[${n.vertex_index}] ${n.id}\n${n.name}` : `${n.id}\n${n.name}`,
      },
      position: positions[n.id] || { x: 400, y: 300 },
    });
  });

  edges.forEach((e, idx) => {
    els.push({
      group: "edges",
      data: {
        id: `ge-${idx}-${e.from}-${e.to}`,
        source: e.from,
        target: e.to,
        label: e.label,
      },
    });
  });
  return els;
}

/* ==================== 1. GRAPH EXPLORER ==================== */
export async function renderGraphExplorer(root, extraHooks = {}) {
  stopAnimationTimer();
  const [graph, comps, adj] = await Promise.all([
    api.getGraph(),
    api.getComponents(),
    api.getAdjacency(),
  ]);
  appState.graphData = graph;
  appState.dsaData.components = comps;
  appState.dsaData.adjacency = adj;

  const selAdj = (adj || []).find((v) => v.id === selectedExplorerNodeId);
  const degree = selAdj ? (selAdj.neighbours || []).length : null;

  root.innerHTML = `
    <div class="dsa-module-head">
      <div>
        <h2 class="dsa-module-title">Graph Explorer (Assessed C Investigation Graph)</h2>
        <p class="setting-desc">Visible vertices and validated deduction edges directly from <code>GET /api/graph</code>. Hypotheses and presentation-only contradictions are excluded.</p>
      </div>
      <div class="dsa-kpi-row">
        <div class="dsa-kpi"><span>Visible Vertices</span><strong>${graph.visible_vertex_count}</strong></div>
        <div class="dsa-kpi"><span>Active Edges</span><strong>${graph.edge_count}</strong></div>
        <div class="dsa-kpi"><span>Components</span><strong>${comps.component_count}</strong></div>
        <div class="dsa-kpi"><span>Isolated Vertices</span><strong>${comps.isolated_count}</strong></div>
      </div>
    </div>

    <div class="dsa-split-grid">
      <div class="dsa-canvas-panel">
        <div id="dsa-explorer-cy" class="dsa-cy-box"></div>
        <div class="dsa-toolbar-mini">
          <button type="button" class="btn btn-ghost btn-compact" id="btn-ge-fit">Fit Graph</button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-ge-clear">Clear Selection</button>
          <button type="button" class="btn btn-secondary btn-compact" id="btn-ge-pres">
            ${appState.dsaPresentationMode ? "Exit Presentation" : "Presentation Mode"}
          </button>
        </div>
      </div>

      <div class="dsa-side-col">
        <div class="shell-panel">
          <h3 class="shell-panel-title">Vertex &amp; Degree Inspector</h3>
          ${
            selAdj
              ? `<div>
                   <div class="ev-id-group" style="margin-bottom:8px;">
                     <span class="ev-id-pill">${escapeHtml(selAdj.id)}</span>
                     <span class="meta-stamp">Index #${selAdj.vertex_index}</span>
                     <span class="meta-stamp">${escapeHtml(selAdj.type)}</span>
                   </div>
                   <p style="margin:6px 0;"><strong>${escapeHtml(selAdj.name)}</strong></p>
                   <p class="setting-desc">Vertex Degree: <strong>${degree}</strong> (${degree === 0 ? "Isolated vertex" : "Connected"})</p>
                   <div class="dsa-mini-list">
                     ${
                       degree
                         ? selAdj.neighbours.map((nb) => `<div>&rarr; <strong>${escapeHtml(nb.dest_id)}</strong> (<em>${escapeHtml(nb.label)}</em>)</div>`).join("")
                         : "<div>No incident validated edges.</div>"
                     }
                   </div>
                 </div>`
              : `<p class="setting-desc">Click any vertex on the graph to highlight its neighbours and inspect its degree and adjacency list.</p>`
          }
        </div>
        ${buildAcademicPanelHtml({
          title: "Undirected Adjacency-List Graph",
          cFunction: "graph.c · graph_add_edge",
          coreTime: "O(V + E) build, O(deg(u)) check",
          coreSpace: "O(V + E)",
          traceOverhead: "None for live structure queries",
          inputSummary: `V=${graph.visible_vertex_count}, E=${graph.edge_count}`,
          pseudocode: [
            "Graph uses adjacency lists adj_lists[V]",
            "Undirected edge (u, v) inserts:",
            "  adj_lists[u] <- node(v, label)",
            "  adj_lists[v] <- node(u, label)",
            "Skips hidden vertices (!v->visible)",
          ],
        })}
      </div>
    </div>`;

  const elements = buildGraphElementsFromApi(graph, appState.collectedEvidence);
  const cy = mountDsaGraph(document.getElementById("dsa-explorer-cy"), elements, {
    onTapNode: (node) => {
      selectedExplorerNodeId = node.id();
      renderGraphExplorer(root, extraHooks);
    },
  });

  if (cy && selectedExplorerNodeId) {
    const t = cy.getElementById(selectedExplorerNodeId);
    if (t.nonempty()) {
      const hood = t.closedNeighborhood();
      cy.elements().difference(hood).addClass("is-dimmed");
      t.addClass("is-current");
    }
  }

  document.getElementById("btn-ge-fit")?.addEventListener("click", () => cy?.fit(undefined, 24));
  document.getElementById("btn-ge-clear")?.addEventListener("click", () => {
    selectedExplorerNodeId = null;
    renderGraphExplorer(root, extraHooks);
  });
  document.getElementById("btn-ge-pres")?.addEventListener("click", () => {
    extraHooks.togglePresentation?.();
  });
}

/* ==================== 2. BFS & CIRCULAR QUEUE ==================== */
export async function renderBfsModule(root, extraHooks = {}) {
  stopAnimationTimer();
  const [graph, adj] = await Promise.all([api.getGraph(), api.getAdjacency()]);
  appState.graphData = graph;
  appState.dsaData.adjacency = adj;

  const allVertices = adj || [];
  let bfsError = null;
  if (!appState.dsaData.bfs) {
    try {
      appState.dsaData.bfs = await api.runBfs(appState.dsaData.bfsSource, appState.dsaData.bfsDest);
      bfsAnim = createAnimState(appState.dsaData.bfs.steps.length);
    } catch (err) {
      bfsError = err.message;
    }
  }

  const paintBfsUi = () => {
    const bfs = appState.dsaData.bfs;
    const steps = bfs?.steps || [];
    const step = bfsAnim.stepIndex >= 0 && steps[bfsAnim.stepIndex] ? steps[bfsAnim.stepIndex] : null;
    const isFinalStep = steps.length > 0 && bfsAnim.stepIndex === steps.length - 1;

    let explain = bfsError || "Select source and destination vertices and run BFS.";
    if (step) {
      explain =
        step.event === "ENQUEUE"
          ? `ENQUEUE ${step.vertex}${step.parent ? ` (discovered from parent ${step.parent})` : " (source root)"} -> visited[${step.vertex}] = true, rear = ${step.queue_rear}`
          : `DEQUEUE ${step.vertex} from front pointer (size now ${step.queue_size}) and inspect its visible neighbours`;
      if (isFinalStep && bfs?.found) {
        explain += ` | PATH FOUND: ${bfs.path.join(" -> ")} (${bfs.edge_count} edges)`;
      } else if (isFinalStep && bfs && !bfs.found) {
        explain += " | Queue exhausted: NO PATH between selected vertices.";
      }
    }

    const histLines = steps.map((s) =>
      s.event === "ENQUEUE"
        ? `ENQUEUE ${s.vertex} (parent=${s.parent || "ROOT"}, size=${s.queue_size}, front=${s.queue_front}, rear=${s.queue_rear})`
        : `DEQUEUE ${s.vertex} (size=${s.queue_size}, front=${s.queue_front}, rear=${s.queue_rear})`
    );

    const cap = bfs?.queue_capacity || 15;
    const slots = step?.queue_slots || new Array(cap).fill(null);

    const queueSlotsHtml = slots
      .map((val, idx) => {
        const isFront = step && step.queue_size > 0 && step.queue_front === idx;
        const isRear = step && step.queue_size > 0 && step.queue_rear === idx;
        return `
          <div class="cq-slot ${val ? "is-occupied" : "is-empty"} ${isFront ? "is-front" : ""} ${isRear ? "is-rear" : ""}">
            <div class="cq-idx">[${idx}]</div>
            <div class="cq-val">${val ? escapeHtml(val) : "&mdash;"}</div>
            <div class="cq-ptr">${isFront && isRear ? "F / R" : isFront ? "FRONT" : isRear ? "REAR" : ""}</div>
          </div>`;
      })
      .join("");

    const activeLine = !step
      ? -1
      : step.event === "ENQUEUE"
        ? (step.parent ? 4 : 1)
        : 2;

    root.innerHTML = `
      <div class="dsa-module-head">
        <div>
          <h2 class="dsa-module-title">BFS Shortest Path &amp; Circular Array Queue</h2>
          <p class="setting-desc">Step-by-step trace from <code>POST /api/graph/bfs</code> showing C <code>CircularQueue</code> indices, wraparound pointers, and parent reconstruction.</p>
        </div>
        <div class="dsa-bfs-presets">
          <button type="button" class="btn btn-secondary btn-compact" data-bfs-preset="C03,S02">Preset: C03 &rarr; S02 (Dev)</button>
          <button type="button" class="btn btn-ghost btn-compact" data-bfs-preset="C03,C03">Same Vertex</button>
          <button type="button" class="btn btn-ghost btn-compact" data-bfs-preset="C08,INCIDENT">Disconnected (Scarf)</button>
          <button type="button" class="btn btn-ghost btn-compact" data-bfs-preset="C03,C10">Test Hidden (C10)</button>
        </div>
      </div>

      <div class="dsa-param-bar">
        <label class="hyp-field">
          <span>Source Vertex</span>
          <select id="bfs-src-sel" class="nb-select">
            ${allVertices.map((v) => `<option value="${escapeHtml(v.id)}" ${appState.dsaData.bfsSource === v.id ? "selected" : ""}>[${v.vertex_index}] ${escapeHtml(v.id)} &mdash; ${escapeHtml(v.name)}${v.visible ? "" : " (Hidden)"}</option>`).join("")}
          </select>
        </label>
        <label class="hyp-field">
          <span>Destination Vertex</span>
          <select id="bfs-dst-sel" class="nb-select">
            ${allVertices.map((v) => `<option value="${escapeHtml(v.id)}" ${appState.dsaData.bfsDest === v.id ? "selected" : ""}>[${v.vertex_index}] ${escapeHtml(v.id)} &mdash; ${escapeHtml(v.name)}${v.visible ? "" : " (Hidden)"}</option>`).join("")}
          </select>
        </label>
        <button type="button" class="btn btn-primary btn-compact" id="btn-run-bfs" style="align-self:flex-end;">Run BFS</button>
      </div>

      ${bfsError ? `<div class="loc-notice loc-notice--error" role="alert">${escapeHtml(bfsError)}</div>` : ""}

      ${buildControlsBarHtml("bfs", bfsAnim, explain)}

      <div class="dsa-split-grid">
        <div class="dsa-canvas-panel">
          <div id="dsa-bfs-cy" class="dsa-cy-box"></div>
          ${
            bfs
              ? `<div class="dsa-path-strip">
                   <div><strong>BFS Visit Order:</strong> ${bfs.visit_order.length ? escapeHtml(bfs.visit_order.join(" -> ")) : "None"}</div>
                   <div><strong>Shortest Path:</strong> ${bfs.found ? `<span style="color:#DFC38D;">${escapeHtml(bfs.path.join(" -> "))}</span> (${bfs.edge_count} edges)` : escapeHtml(bfs.status)}</div>
                 </div>`
              : ""
          }
        </div>

        <div class="dsa-side-col">
          <div class="shell-panel">
            <div class="nb-finding-head">
              <h3 class="shell-panel-title" style="margin:0;">Circular Queue Buffer</h3>
              <span class="meta-stamp">Cap: ${cap} &middot; Size: ${step?.queue_size ?? 0} &middot; F:${step?.queue_front ?? 0} R:${step?.queue_rear ?? cap - 1}</span>
            </div>
            <div class="cq-grid">${queueSlotsHtml}</div>
            <div class="dsa-array-pair">
              <div><strong>Visited:</strong> ${step?.visited?.length ? escapeHtml(step.visited.join(", ")) : "—"}</div>
              <div><strong>Parents:</strong> ${step && Object.keys(step.parents || {}).length ? escapeHtml(Object.entries(step.parents).map(([k, v]) => `${k}<-${v}`).join(", ")) : "—"}</div>
            </div>
          </div>

          <div class="shell-panel">
            <h3 class="shell-panel-title">Execution History</h3>
            ${buildExecutionHistoryHtml(histLines, bfsAnim.stepIndex)}
          </div>

          ${buildAcademicPanelHtml({
            title: "BFS with Circular Queue",
            cFunction: "bfs.c · bfs_shortest_path",
            coreTime: "O(V + E)",
            coreSpace: "O(V) (visited, parent, queue)",
            traceOverhead: "O(steps * V) queue snapshots for playback",
            inputSummary: `V=${graph.visible_vertex_count}, E=${graph.edge_count}`,
            opCountLabel: `Steps=${steps.length}`,
            activeLine,
            pseudocode: [
              "queue_init(&q, V); visited[src]=true;",
              "queue_enqueue(&q, src); // ENQUEUE",
              "while (!queue_is_empty(&q)) { u=dequeue(&q);",
              "  for v in adj[u]: if !visited[v]:",
              "    visited[v]=true; parent[v]=u; enqueue(v);",
              "} // reconstruct backward via parent[]",
            ],
          })}
        </div>
      </div>`;

    const els = buildGraphElementsFromApi(graph, appState.collectedEvidence);
    const cy = mountDsaGraph(document.getElementById("dsa-bfs-cy"), els);
    if (cy && step) {
      cy.batch(() => {
        (step.visited || []).forEach((vid) => cy.getElementById(vid).addClass("is-visited"));
        (step.queue || []).forEach((qid) => cy.getElementById(qid).addClass("is-queued"));
        if (step.vertex) {
          cy.getElementById(step.vertex).addClass("is-current");
        }
        if (isFinalStep && bfs?.found) {
          for (let i = 0; i < bfs.path.length; i++) {
            cy.getElementById(bfs.path[i]).addClass("is-path");
            if (i < bfs.path.length - 1) {
              const a = bfs.path[i];
              const b = bfs.path[i + 1];
              cy.edges().filter((e) => (e.source().id() === a && e.target().id() === b) || (e.source().id() === b && e.target().id() === a)).addClass("is-path-edge");
            }
          }
        }
      });
    }

    document.getElementById("btn-run-bfs")?.addEventListener("click", async () => {
      bfsAnim.playing = false;
      stopAnimationTimer();
      appState.dsaData.bfsSource = document.getElementById("bfs-src-sel")?.value || "C03";
      appState.dsaData.bfsDest = document.getElementById("bfs-dst-sel")?.value || "S02";
      try {
        appState.dsaData.bfs = await api.runBfs(appState.dsaData.bfsSource, appState.dsaData.bfsDest);
        bfsAnim = createAnimState(appState.dsaData.bfs.steps.length);
        bfsError = null;
      } catch (err) {
        appState.dsaData.bfs = null;
        bfsAnim = createAnimState(0);
        bfsError = err.message;
      }
      paintBfsUi();
    });

    document.querySelectorAll("[data-bfs-preset]").forEach((btn) => {
      btn.addEventListener("click", async () => {
        const [s, d] = btn.dataset.bfsPreset.split(",");
        appState.dsaData.bfsSource = s;
        appState.dsaData.bfsDest = d;
        bfsAnim.playing = false;
        stopAnimationTimer();
        try {
          appState.dsaData.bfs = await api.runBfs(s, d);
          bfsAnim = createAnimState(appState.dsaData.bfs.steps.length);
          bfsError = null;
        } catch (err) {
          appState.dsaData.bfs = null;
          bfsAnim = createAnimState(0);
          bfsError = err.message;
        }
        paintBfsUi();
      });
    });

    bindControlsBar("bfs", bfsAnim, paintBfsUi, extraHooks);
  };

  paintBfsUi();
}

/* ==================== 3. DFS & CONNECTED COMPONENTS ==================== */
export async function renderDfsModule(root, extraHooks = {}) {
  stopAnimationTimer();
  const [graph, adj, comps] = await Promise.all([
    api.getGraph(),
    api.getAdjacency(),
    api.getComponents(),
  ]);
  appState.graphData = graph;
  appState.dsaData.adjacency = adj;
  appState.dsaData.components = comps;

  let dfsError = null;
  if (!appState.dsaData.dfs) {
    try {
      appState.dsaData.dfs = await api.runDfs(appState.dsaData.dfsStart);
      dfsAnim = createAnimState(appState.dsaData.dfs.events.length);
    } catch (err) {
      dfsError = err.message;
    }
  }

  const paintDfsUi = () => {
    const traceSource = dfsSubMode === "components" ? comps.trace : appState.dsaData.dfs;
    const events = traceSource?.events || [];
    const curEv = dfsAnim.stepIndex >= 0 && events[dfsAnim.stepIndex] ? events[dfsAnim.stepIndex] : null;

    /* Deterministically reconstruct call stack & visited vertices up to stepIndex */
    const callStack = [];
    const visitedSet = new Set();
    for (let i = 0; i <= dfsAnim.stepIndex && i < events.length; i++) {
      const e = events[i];
      if (e.event === "VISIT") {
        visitedSet.add(e.vertex);
        callStack.push({ vertex: e.vertex, depth: e.depth, compId: e.component_id });
      } else if (e.event === "BACKTRACK") {
        if (callStack.length && callStack[callStack.length - 1].vertex === e.vertex) {
          callStack.pop();
        }
      }
    }

    let explain = dfsError || "Run DFS traversal or inspect Connected Components.";
    if (curEv) {
      if (curEv.event === "VISIT") {
        explain = `VISIT ${curEv.vertex} at recursion depth ${curEv.depth} (Component #${curEv.component_id}${curEv.parent ? `, parent=${curEv.parent}` : ", root"})`;
      } else if (curEv.event === "SKIP_CYCLE") {
        explain = `SKIP_CYCLE at ${curEv.vertex} (already visited via another branch — cycle safely avoided!)`;
      } else {
        explain = `BACKTRACK from ${curEv.vertex} (depth ${curEv.depth}) back to ${curEv.parent || "caller"}`;
      }
    }

    const histLines = events.map(
      (e) => `[d=${e.depth} | C${e.component_id}] ${e.event}: ${e.vertex}${e.parent ? ` (parent ${e.parent})` : ""}`
    );

    const activeLine = !curEv ? -1 : curEv.event === "VISIT" ? 1 : curEv.event === "SKIP_CYCLE" ? 3 : 4;

    root.innerHTML = `
      <div class="dsa-module-head">
        <div>
          <h2 class="dsa-module-title">Recursive DFS &amp; Connected Components</h2>
          <p class="setting-desc">Visualises <code>dfs.c</code> call stack frames, cycle prevention, backtracking, and separate evidence groups (e.g. Scarf group C08&ndash;C09).</p>
        </div>
        <div class="dsa-speed-group">
          <button type="button" class="dsa-speed-btn ${dfsSubMode === "traverse" ? "is-active" : ""}" data-dfs-sub="traverse">Single-Start DFS</button>
          <button type="button" class="dsa-speed-btn ${dfsSubMode === "components" ? "is-active" : ""}" data-dfs-sub="components">All Connected Components (${comps.component_count})</button>
        </div>
      </div>

      ${
        dfsSubMode === "traverse"
          ? `<div class="dsa-param-bar">
               <label class="hyp-field">
                 <span>Start Vertex</span>
                 <select id="dfs-start-sel" class="nb-select">
                   ${(adj || []).map((v) => `<option value="${escapeHtml(v.id)}" ${appState.dsaData.dfsStart === v.id ? "selected" : ""}>[${v.vertex_index}] ${escapeHtml(v.id)} &mdash; ${escapeHtml(v.name)}${v.visible ? "" : " (Hidden)"}</option>`).join("")}
                 </select>
               </label>
               <button type="button" class="btn btn-primary btn-compact" id="btn-run-dfs" style="align-self:flex-end;">Run DFS Traversal</button>
             </div>`
          : ""
      }

      ${dfsError ? `<div class="loc-notice loc-notice--error">${escapeHtml(dfsError)}</div>` : ""}

      ${buildControlsBarHtml("dfs", dfsAnim, explain)}

      <div class="dsa-split-grid">
        <div class="dsa-canvas-panel">
          <div id="dsa-dfs-cy" class="dsa-cy-box"></div>
          <div class="dsa-path-strip">
            <div><strong>Visit Order:</strong> ${traceSource?.visit_order?.length ? escapeHtml(traceSource.visit_order.join(" -> ")) : "—"}</div>
            <div><strong>Max Recursion Depth:</strong> ${traceSource?.max_depth ?? 0}</div>
          </div>
        </div>

        <div class="dsa-side-col">
          <div class="shell-panel">
            <h3 class="shell-panel-title">Recursion Call Stack (Depth: ${callStack.length})</h3>
            <div class="dsa-callstack">
              ${
                callStack.length
                  ? callStack.slice().reverse().map((fr) => `<div class="dsa-stack-frame">depth ${fr.depth}: <strong>dfs(${escapeHtml(fr.vertex)})</strong></div>`).join("")
                  : `<div class="setting-desc">Call stack empty.</div>`
              }
            </div>
          </div>

          <div class="shell-panel">
            <h3 class="shell-panel-title">Connected Components (${comps.component_count} groups &middot; ${comps.isolated_count} isolated)</h3>
            <div class="dsa-comp-list">
              ${(comps.components || [])
                .map((c, idx) => {
                  const col = COMP_COLORS[idx % COMP_COLORS.length];
                  return `
                    <div class="dsa-comp-chip" style="border-left:4px solid ${col};">
                      <div>
                        <strong>Component #${c.component_id}</strong> (${c.size} vertices${c.is_isolated ? " · Isolated" : ""})
                      </div>
                      <div class="setting-desc" style="margin:2px 0 0;">${escapeHtml(c.vertices.join(", "))}</div>
                    </div>`;
                })
                .join("")}
            </div>
          </div>

          <div class="shell-panel">
            <h3 class="shell-panel-title">DFS Event Log</h3>
            ${buildExecutionHistoryHtml(histLines, dfsAnim.stepIndex)}
          </div>

          ${buildAcademicPanelHtml({
            title: "Recursive DFS & Components",
            cFunction: "dfs.c · dfs_find_components",
            coreTime: "O(V + E)",
            coreSpace: "O(V) (visited[] + call stack)",
            traceOverhead: "O(V + E) event log entries (bounded)",
            inputSummary: `Max Depth=${traceSource?.max_depth ?? 0}, Components=${comps.component_count}`,
            opCountLabel: `Events=${events.length}`,
            activeLine,
            pseudocode: [
              "void dfs(g, u, parent, depth, comp_id) {",
              "  visited[u] = true; emit(VISIT, u, depth);",
              "  for v in adj[u]:",
              "    if !visited[v]: dfs(g, v, u, depth+1);",
              "    else if v != parent: emit(SKIP_CYCLE, v);",
              "  emit(BACKTRACK, u, depth);",
              "}",
            ],
          })}
        </div>
      </div>`;

    const els = buildGraphElementsFromApi(graph, appState.collectedEvidence);
    const cy = mountDsaGraph(document.getElementById("dsa-dfs-cy"), els);
    if (cy) {
      cy.batch(() => {
        if (dfsSubMode === "components") {
          (comps.components || []).forEach((c, idx) => {
            const col = COMP_COLORS[idx % COMP_COLORS.length];
            c.vertices.forEach((vid) => {
              const node = cy.getElementById(vid);
              node.style("border-color", col);
              if (c.is_isolated) {
                node.addClass("is-isolated");
              }
            });
          });
        }
        visitedSet.forEach((vid) => cy.getElementById(vid).addClass("is-visited"));
        callStack.forEach((fr) => cy.getElementById(fr.vertex).addClass("is-stack"));
        if (curEv?.vertex) {
          cy.getElementById(curEv.vertex).addClass("is-current");
        }
      });
    }

    document.querySelectorAll("[data-dfs-sub]").forEach((btn) => {
      btn.addEventListener("click", () => {
        dfsSubMode = btn.dataset.dfsSub;
        const src = dfsSubMode === "components" ? comps.trace : appState.dsaData.dfs;
        dfsAnim = createAnimState(src?.events?.length || 0);
        paintDfsUi();
      });
    });

    document.getElementById("btn-run-dfs")?.addEventListener("click", async () => {
      dfsAnim.playing = false;
      stopAnimationTimer();
      appState.dsaData.dfsStart = document.getElementById("dfs-start-sel")?.value || "INCIDENT";
      try {
        appState.dsaData.dfs = await api.runDfs(appState.dsaData.dfsStart);
        dfsAnim = createAnimState(appState.dsaData.dfs.events.length);
        dfsError = null;
      } catch (err) {
        appState.dsaData.dfs = null;
        dfsAnim = createAnimState(0);
        dfsError = err.message;
      }
      paintDfsUi();
    });

    bindControlsBar("dfs", dfsAnim, paintDfsUi, extraHooks);
  };

  paintDfsUi();
}

/* ==================== 6. LINKED LIST ADJACENCY ==================== */
export async function renderAdjacencyModule(root) {
  stopAnimationTimer();
  const [graph, adj] = await Promise.all([api.getGraph(), api.getAdjacency()]);
  appState.graphData = graph;
  appState.dsaData.adjacency = adj;

  const selId = appState.dsaData.adjSelectedId || "INCIDENT";
  const selectedRow = (adj || []).find((a) => a.id === selId) || (adj || [])[0];

  root.innerHTML = `
    <div class="dsa-module-head">
      <div>
        <h2 class="dsa-module-title">Adjacency Linked Lists (<code>GraphAdjNode</code> Chains)</h2>
        <p class="setting-desc">Direct representation from <code>GET /api/dsa/adjacency</code> showing head pointers, next-pointer links, symmetric undirected edges, and <code>NULL</code> terminators.</p>
      </div>
    </div>

    <div class="dsa-split-grid">
      <div class="shell-panel" style="overflow-x:auto;">
        <h3 class="shell-panel-title">Vertex Array &amp; Linked Chains (Select any vertex)</h3>
        <div class="adj-list-rows">
          ${(adj || [])
            .map((row) => {
              const isSel = row.id === selectedRow?.id;
              const chainHtml = (row.neighbours || []).length
                ? row.neighbours
                    .map(
                      (nb) =>
                        `<span class="adj-arrow">&rarr;</span>
                         <span class="adj-node-box">
                           <strong>[${nb.dest_vertex}] ${escapeHtml(nb.dest_id)}</strong>
                           <small>${escapeHtml(nb.label)}</small>
                         </span>`
                    )
                    .join("")
                : `<span class="adj-arrow">&rarr;</span>`;
              return `
                <button type="button"
                        class="adj-row-btn ${isSel ? "is-selected" : ""} ${row.visible ? "" : "is-hidden-v"}"
                        data-adj-select="${escapeHtml(row.id)}">
                  <div class="adj-head-cell">
                    <span class="ev-id-pill">[${row.vertex_index}] ${escapeHtml(row.id)}</span>
                    ${!row.visible ? `<span class="meta-stamp">Hidden</span>` : ""}
                  </div>
                  <div class="adj-chain-cell">
                    ${chainHtml}
                    <span class="adj-arrow">&rarr;</span>
                    <span class="adj-null">NULL</span>
                  </div>
                </button>`;
            })
            .join("")}
        </div>
      </div>

      <div class="dsa-side-col">
        <div class="dsa-canvas-panel">
          <div id="dsa-adj-cy" class="dsa-cy-box" style="height:360px;"></div>
        </div>
        ${buildAcademicPanelHtml({
          title: "Symmetric Undirected Chains",
          cFunction: "graph.c · graph_add_edge",
          coreTime: "O(deg(u) + deg(v)) insert",
          coreSpace: "O(V + 2E) heap nodes",
          traceOverhead: "None (direct list walk)",
          inputSummary: `Vertices=${(adj || []).length}, Undirected Edges=${graph.edge_count}`,
          pseudocode: [
            "adj_lists[u] = new GraphAdjNode(v, label, adj_lists[u]);",
            "adj_lists[v] = new GraphAdjNode(u, label, adj_lists[v]);",
            "// Every edge is stored twice (in u's & v's chain)",
          ],
        })}
      </div>
    </div>`;

  const els = buildGraphElementsFromApi(graph, appState.collectedEvidence);
  const cy = mountDsaGraph(document.getElementById("dsa-adj-cy"), els, {
    onTapNode: (node) => {
      appState.dsaData.adjSelectedId = node.id();
      renderAdjacencyModule(root);
    },
  });

  if (cy && selectedRow) {
    const t = cy.getElementById(selectedRow.id);
    if (t.nonempty()) {
      const hood = t.closedNeighborhood();
      cy.elements().difference(hood).addClass("is-dimmed");
      t.addClass("is-current");
      t.connectedEdges().addClass("is-active-edge");
    }
  }

  root.querySelectorAll("[data-adj-select]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.dsaData.adjSelectedId = btn.dataset.adjSelect;
      renderAdjacencyModule(root);
    });
  });
}
