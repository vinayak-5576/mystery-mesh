/* Post-Solution What-if Analysis Sandbox (100% C-driven /api/whatif/* state). */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { computeInitialNodePositions } from "./board-layout.js?v=5d";
import { playRegularChime } from "./audio.js?v=5d";
import { showShellView } from "./navigation.js?v=5d";
import { escapeHtml } from "./utils.js?v=5d";

let whatifCy = null;

export function destroyWhatIfCy() {
  if (whatifCy) {
    whatifCy.destroy();
    whatifCy = null;
  }
}

export async function enterOrResumeWhatIf(refreshDataFn) {
  if (!appState.gameState?.solved) {
    return null;
  }
  try {
    const data = appState.gameState.whatif_active
      ? await api.getWhatIf()
      : await api.enterWhatIf();
    appState.dsaData.whatif = data;
    if (refreshDataFn) {
      await refreshDataFn();
    }
    return data;
  } catch (err) {
    return null;
  }
}

export async function renderWhatIfModule(root, refreshDataFn) {
  const solved = Boolean(appState.gameState?.solved);

  if (!solved) {
    root.innerHTML = `
      <div class="shell-panel">
        <div class="meta-stamp meta-stamp--wine" style="margin-bottom:10px;">Locked Until Case Resolution</div>
        <h2 class="dsa-module-title">What-if Analysis Sandbox</h2>
        <p class="setting-desc">
          Post-solution What-if Analysis unlocks only after solving the mystery so your live investigation remains untouched. Solve the case via <strong>Final Accusation</strong>, then return here or click <strong>What-if Analysis</strong> from Case Resolution.
        </p>
      </div>`;
    return;
  }

  if (!appState.gameState.whatif_active) {
    root.innerHTML = `
      <div class="shell-panel">
        <div class="meta-stamp meta-stamp--emerald" style="margin-bottom:10px;">Case Solved &middot; Sandbox Ready</div>
        <h2 class="dsa-module-title">Enter Post-Solution What-if Analysis</h2>
        <p class="setting-desc">
          The C backend snapshots your original solved state, verdict, statistics, dialogue history, and hypotheses before entering the sandbox. You may temporarily remove or restore eligible evidence links to observe how candidate sets, the graph, and the proof expression tree respond.
        </p>
        <div style="margin-top:16px;">
          <button type="button" class="btn btn-primary" id="btn-wi-enter">Enter What-if Sandbox</button>
        </div>
      </div>`;

    document.getElementById("btn-wi-enter")?.addEventListener("click", async () => {
      if (appState.busy) {
        return;
      }
      appState.busy = true;
      try {
        appState.dsaData.whatif = await api.enterWhatIf();
        playRegularChime();
        if (refreshDataFn) {
          await refreshDataFn();
        }
        await renderWhatIfModule(root, refreshDataFn);
      } finally {
        appState.busy = false;
      }
    });
    return;
  }

  /* Active sandbox: resume via GET /api/whatif if local cache isn't loaded (e.g. after browser refresh). */
  if (!appState.dsaData.whatif) {
    try {
      appState.dsaData.whatif = await api.getWhatIf();
    } catch (_) {
      return;
    }
  }

  const wi = appState.dsaData.whatif;
  const links = wi.links || [];
  const origSet = new Set((wi.original_candidates || []).map((c) => c.id));
  const curSet = new Set((wi.candidates || []).map((c) => c.id));
  const changedCount = links.filter((l) => l.active !== l.originally_active).length;

  root.innerHTML = `
    <div class="dsa-module-head">
      <div>
        <div class="meta-stamp meta-stamp--amber" style="margin-bottom:6px;">What-if Sandbox Active &middot; Original Solved State Preserved</div>
        <h2 class="dsa-module-title">Counterfactual Evidence Playground</h2>
        <p class="setting-desc">${escapeHtml(wi.message || "Toggle eligible evidence conditions below to observe live C deduction & graph changes.")}</p>
      </div>
      <div class="dsa-player-btns">
        <button type="button" class="btn btn-wine btn-compact" id="btn-wi-exit">Exit &amp; Restore Solved State</button>
      </div>
    </div>

    <div class="wi-status-strip">
      <div class="wi-stat-box">
        <span>Proof Expression</span>
        <strong style="color:${wi.proof_satisfied ? "#9BD0A8" : "#F4C3C8"};">
          ${wi.proof_satisfied ? "SATISFIED (TRUE)" : "INCOMPLETE (FALSE)"}
        </strong>
      </div>
      <div class="wi-stat-box">
        <span>Current Candidates (${wi.candidate_count})</span>
        <strong>${(wi.candidates || []).map((c) => escapeHtml(c.name)).join(", ") || "None"}</strong>
      </div>
      <div class="wi-stat-box">
        <span>Original Solved Baseline (${wi.original_candidate_count})</span>
        <span>${(wi.original_candidates || []).map((c) => escapeHtml(c.name)).join(", ") || "Isha"}</span>
      </div>
      <div class="wi-stat-box">
        <span>Sandbox Modifications</span>
        <strong>${changedCount} link change${changedCount === 1 ? "" : "s"}</strong>
      </div>
    </div>

    <div class="wi-workbench-grid">
      <div class="shell-panel">
        <h3 class="shell-panel-title">Evidence Condition Toggles</h3>
        <div class="wi-links-list">
          ${links
            .map((lnk) => {
              const modified = lnk.active !== lnk.originally_active;
              const lockedUndiscovered = !lnk.active && !lnk.evidence_discovered;
              return `
                <div class="wi-link-row ${lnk.active ? "is-active-link" : "is-inactive-link"} ${modified ? "is-modified-link" : ""}">
                  <div class="wi-link-info">
                    <div class="wi-link-top">
                      <span class="ev-id-pill">Link ${escapeHtml(lnk.id)}</span>
                      <strong>${escapeHtml(lnk.evidence_a_id)} &harr; ${escapeHtml(lnk.evidence_b_id)}</strong>
                      <span class="meta-stamp">${escapeHtml(lnk.relation)}</span>
                      ${modified ? `<span class="meta-stamp meta-stamp--amber">Modified</span>` : ""}
                      ${!lnk.constrains_suspects ? `<span class="meta-stamp">Non-Constraining</span>` : ""}
                    </div>
                    <div class="setting-desc" style="margin-top:4px;">${escapeHtml(lnk.consequence || "")}</div>
                  </div>
                  <div>
                    ${
                      lockedUndiscovered
                        ? `<button type="button" class="btn btn-ghost btn-compact" disabled title="Requires undiscovered evidence in solved session">
                             Evidence Undiscovered
                           </button>`
                        : `<button type="button"
                                   class="btn ${lnk.active ? "btn-wine" : "btn-secondary"} btn-compact"
                                   data-wi-toggle="${escapeHtml(lnk.id)}"
                                   data-wi-action="${lnk.active ? "remove" : "restore"}">
                             ${lnk.active ? "Remove Link" : "Restore / Enable"}
                           </button>`
                    }
                  </div>
                </div>`;
            })
            .join("")}
        </div>

        <h3 class="shell-panel-title" style="margin-top:18px;">Live Proof Expression Truth Trace</h3>
        <div class="wi-eval-chips">
          ${(wi.eval_trace?.steps || [])
            .map(
              (st) => `
              <span class="meta-stamp ${st.value ? "meta-stamp--emerald" : "meta-stamp--wine"}">
                ${escapeHtml(st.token)}: ${st.value ? "T" : "F"}
              </span>`
            )
            .join(" &rarr; ")}
        </div>
      </div>

      <div class="dsa-side-col">
        <div class="dsa-canvas-panel">
          <div id="dsa-whatif-cy" class="dsa-cy-box" style="height:400px;"></div>
          <div class="dsa-path-strip">
            <div><strong>Visible Vertices:</strong> ${wi.graph?.visible_vertex_count ?? 0}</div>
            <div><strong>Graph Edges:</strong> ${wi.graph?.edge_count ?? 0}</div>
          </div>
        </div>

        <div class="shell-panel">
          <h3 class="shell-panel-title">Diff vs Solved Investigation</h3>
          <p class="setting-desc">
            ${
              Array.from(curSet).some((id) => !origSet.has(id))
                ? `Removing constraints expanded candidate pool to include: <strong>${(wi.candidates || []).filter((c) => !origSet.has(c.id)).map((c) => escapeHtml(c.name)).join(", ")}</strong>.`
                : "Candidate pool currently matches original solved suspect."
            }
          </p>
        </div>
      </div>
    </div>`;

  /* Mount live Cytoscape graph for current What-if state */
  destroyWhatIfCy();
  const cyEl = document.getElementById("dsa-whatif-cy");
  if (cyEl && typeof window.cytoscape === "function" && wi.graph) {
    const positions = computeInitialNodePositions(wi.graph.nodes || [], appState.collectedEvidence || []);
    const els = [];
    (wi.graph.nodes || []).forEach((n) => {
      els.push({
        group: "nodes",
        data: { id: n.id, type: n.type, label: `${n.id}\n${n.name}` },
        position: positions[n.id] || { x: 400, y: 260 },
      });
    });
    (wi.graph.edges || []).forEach((e, idx) => {
      els.push({
        group: "edges",
        data: { id: `we-${idx}-${e.from}-${e.to}`, source: e.from, target: e.to, label: e.label },
      });
    });
    whatifCy = window.cytoscape({
      container: cyEl,
      elements: els,
      layout: { name: "preset" },
      style: [
        {
          selector: "node",
          style: {
            shape: "round-rectangle",
            width: 108,
            height: 42,
            "background-color": "#18202C",
            "border-width": 1.6,
            "border-color": "#8A7144",
            label: "data(label)",
            "text-wrap": "wrap",
            "text-max-width": 98,
            "font-size": 10,
            color: "#EDE6D8",
            "text-valign": "center",
            "text-halign": "center",
          },
        },
        {
          selector: 'node[type="SUSPECT"]',
          style: { "border-color": "#5DA8D9", "background-color": "#142230" },
        },
        {
          selector: 'node[type="INCIDENT"]',
          style: { "border-color": "#DFC38D", "background-color": "#261E16" },
        },
        {
          selector: "edge",
          style: {
            "line-color": "#C9A96E",
            width: 2.2,
            "curve-style": "bezier",
            label: "data(label)",
            "font-size": 9,
            color: "#DFC38D",
            "text-background-color": "#0B1018",
            "text-background-opacity": 0.9,
          },
        },
      ],
    });
    whatifCy.fit(undefined, 20);
  }

  root.querySelectorAll("[data-wi-toggle]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      if (appState.busy) {
        return;
      }
      appState.busy = true;
      const linkId = btn.dataset.wiToggle;
      const act = btn.dataset.wiAction;
      try {
        appState.dsaData.whatif =
          act === "remove" ? await api.whatIfRemove(linkId) : await api.whatIfRestore(linkId);
        playRegularChime();
        if (refreshDataFn) {
          await refreshDataFn();
        }
        await renderWhatIfModule(root, refreshDataFn);
      } catch (err) {
        if (appState.dsaData.whatif) {
          appState.dsaData.whatif.message = err.message;
        }
        await renderWhatIfModule(root, refreshDataFn);
      } finally {
        appState.busy = false;
      }
    });
  });

  document.getElementById("btn-wi-exit")?.addEventListener("click", async () => {
    if (appState.busy) {
      return;
    }
    appState.busy = true;
    try {
      await api.exitWhatIf();
      appState.dsaData.whatif = null;
      playRegularChime();
      if (refreshDataFn) {
        await refreshDataFn();
      }
      showShellView("resolution");
    } finally {
      appState.busy = false;
    }
  });
}
