/* Interactive Detective Evidence Board Screen Controller. */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { playDiscoveryTone, playRegularChime } from "./audio.js?v=5d";
import { openCollectedEvidenceModal } from "./evidence.js?v=5d";
import { openInterrogationForSuspect } from "./interrogation.js?v=5d";
import { showShellView } from "./navigation.js?v=5d";
import {
  clearSavedPositions,
  computeInitialNodePositions,
  saveNodePosition,
} from "./board-layout.js?v=5d";
import {
  applyBoardVisualFilters,
  getBoardCy,
  initOrSyncBoardCy,
  pulseNewEdgeAnimation,
} from "./board-interactions.js?v=5d";
import {
  bindHypothesisForm,
  buildHypothesesCardsHtml,
  buildHypothesisFormHtml,
  deleteHypothesis,
} from "./hypotheses.js?v=5d";
import { escapeHtml, getEvidenceMeta, getSuspectPortrait } from "./utils.js?v=5d";

function setBoardNotice(type, text) {
  appState.boardNotice = text ? { type, text } : null;
}

async function handleCreateConnectionSubmit(evA, evB, relation, refreshDataFn) {
  if (appState.busy) {
    return;
  }
  if (appState.gameState?.solved) {
    setBoardNotice("error", "Case is solved; validated board links are read-only.");
    renderBoardView(refreshDataFn);
    return;
  }
  appState.busy = true;
  try {
    const res = await api.createConnection(evA, evB, relation);
    playDiscoveryTone();
    appState.boardConnectMode = false;
    appState.boardFirstNodeId = null;
    appState.boardSecondNodeId = null;
    appState.boardShowRelationModal = false;
    setBoardNotice("success", res.message || `Link [${res.link_id}] established.`);
    if (refreshDataFn) {
      await refreshDataFn();
    }
    const prefix = res.link_id === "E" ? `mis-${res.link_id}` : `val-${res.link_id}`;
    pulseNewEdgeAnimation(prefix);
  } catch (err) {
    setBoardNotice("error", err.message);
    appState.boardConnectMode = false;
    appState.boardFirstNodeId = null;
    appState.boardSecondNodeId = null;
    appState.boardShowRelationModal = false;
    renderBoardView(refreshDataFn);
  } finally {
    appState.busy = false;
  }
}

function renderInspectorHtml() {
  const sel = appState.boardSelectedElement;
  const suspects = appState.suspects || [];
  const collected = appState.collectedEvidence || [];
  const connections = appState.connectionsData || { validated_links: [], explained_misleading: [] };
  const contradictions = appState.contradictionsData?.confirmed || [];
  const hypotheses = appState.hypotheses || [];
  const solved = Boolean(appState.gameState?.solved);

  if (!sel) {
    return `
      <div class="board-inspector-empty">
        <h3>Contextual Inspector</h3>
        <p class="setting-desc">
          Select any incident dossier, suspect photograph, pinned evidence card, or connecting thread on the corkboard to inspect details.
        </p>
        <div class="board-stats-mini">
          <div><strong>Validated Links:</strong> ${(connections.validated_links || []).length}</div>
          <div><strong>Misleading Explained:</strong> ${(connections.explained_misleading || []).length}</div>
          <div><strong>Contradictions Shown:</strong> ${contradictions.length}</div>
          <div><strong>Working Hypotheses:</strong> ${hypotheses.length}</div>
        </div>
      </div>`;
  }

  if (sel.kind === "node") {
    if (sel.id === "INCIDENT") {
      return `
        <div class="board-insp-card">
          <div class="meta-stamp">Central Case Dossier</div>
          <h3 class="board-insp-title">${escapeHtml(appState.gameState?.title || "Incident")}</h3>
          <p class="setting-desc">${escapeHtml(appState.gameState?.briefing || "")}</p>
        </div>`;
    }

    const sObj = suspects.find((s) => s.id === sel.id);
    if (sObj) {
      const suspHyps = hypotheses.filter((h) => h.suspect_id === sObj.id);
      const suspContras = contradictions.filter((c) => c.suspect_id === sObj.id);
      return `
        <div class="board-insp-card">
          <div class="board-insp-portrait-row">
            <img class="board-insp-thumb" src="${escapeHtml(getSuspectPortrait(sObj.id))}" alt="${escapeHtml(sObj.name)}" />
            <div>
              <div class="ev-type-label">${escapeHtml(sObj.id)} &middot; ${escapeHtml(sObj.role)}</div>
              <h3 class="board-insp-title">${escapeHtml(sObj.name)}</h3>
              <div class="ws-suspect-badges">
                <span class="meta-stamp ${sObj.interviewed ? "meta-stamp--emerald" : ""}">${sObj.interviewed ? "Interviewed" : "Unquestioned"}</span>
                ${sObj.confronted ? `<span class="meta-stamp meta-stamp--wine">Confronted</span>` : ""}
              </div>
            </div>
          </div>
          <p class="setting-desc">${escapeHtml(sObj.background || "")}</p>
          ${
            sObj.interviewed && sObj.alibi_summary
              ? `<div class="dossier-alibi"><strong>Alibi:</strong> ${escapeHtml(sObj.alibi_summary)}</div>`
              : `<div class="dossier-alibi dossier-alibi--locked">Question ${escapeHtml(sObj.name)} to record alibi details.</div>`
          }
          <div class="board-insp-sub">Contradictions exposed: ${suspContras.length} &middot; Hypotheses: ${suspHyps.length}</div>
          <div class="board-insp-btns">
            <button type="button" class="btn btn-secondary btn-compact" data-insp-interrogate="${escapeHtml(sObj.id)}">
              Open Interrogation
            </button>
            <button type="button" class="btn btn-ghost btn-compact" id="btn-insp-toggle-neighbors">
              ${appState.boardHighlightNeighbors ? "Show All Cards" : "Highlight Neighbours"}
            </button>
          </div>
        </div>`;
    }

    const evObj = collected.find((e) => e.id === sel.id);
    if (evObj) {
      const meta = getEvidenceMeta(evObj.id);
      return `
        <div class="board-insp-card">
          <div class="ev-id-group">
            <span class="ev-id-pill">${escapeHtml(evObj.id)}</span>
            <span class="ev-type-label">${escapeHtml(meta.typeLabel)}</span>
          </div>
          <h3 class="board-insp-title">${escapeHtml(evObj.title)}</h3>
          <div class="nb-ev-loc">${escapeHtml(evObj.location_name)}</div>
          <p class="board-insp-prose">${escapeHtml(evObj.text)}</p>
          <div class="board-insp-btns">
            <button type="button" class="btn btn-secondary btn-compact" data-insp-open-modal="${escapeHtml(evObj.id)}">
              Full Inspection Card
            </button>
            ${
              !solved
                ? `<button type="button" class="btn btn-primary btn-compact" data-insp-start-link="${escapeHtml(evObj.id)}">
                     Connect From ${escapeHtml(evObj.id)}
                   </button>`
                : ""
            }
            <button type="button" class="btn btn-ghost btn-compact" id="btn-insp-toggle-neighbors">
              ${appState.boardHighlightNeighbors ? "Show All Cards" : "Highlight Neighbours"}
            </button>
          </div>
        </div>`;
    }
  }

  /* Thread / Edge selected */
  if (sel.kind === "edge") {
    const cy = getBoardCy();
    const d = sel.data || (cy ? cy.getElementById(sel.id)?.data() : null) || {};
    if (d.edgeKind === "hypothesis") {
      return `
        <div class="board-insp-card">
          <span class="meta-stamp meta-stamp--amber">Unverified Hypothesis</span>
          <h3 class="board-insp-title">H${String(d.hypothesisId || "").padStart(2, "0")}: ${escapeHtml(d.evidenceId)} &dash;&rsaquo; ${escapeHtml(d.suspectId)}</h3>
          <p class="setting-desc">${escapeHtml(d.note || "")}</p>
          <p class="hyp-isolation-hint">Isolated from C deduction rules and final verdict evaluation.</p>
          ${
            !solved
              ? `<button type="button" class="btn btn-wine btn-compact" data-insp-rm-hyp="${escapeHtml(String(d.hypothesisId))}">
                   Remove Hypothesis
                 </button>`
              : ""
          }
        </div>`;
    }
    if (d.edgeKind === "contradiction") {
      return `
        <div class="board-insp-card">
          <span class="meta-stamp meta-stamp--wine">Confirmed Contradiction &middot; ${escapeHtml(d.contradictionId)}</span>
          <h3 class="board-insp-title">${escapeHtml(d.evidenceId)} refutes ${escapeHtml(d.suspectId)}</h3>
          <p class="setting-desc"><strong>Claim:</strong> ${escapeHtml(d.claimSummary || "")}</p>
          <p class="setting-desc"><strong>Reality:</strong> ${escapeHtml(d.findingText || "")}</p>
        </div>`;
    }
    if (d.edgeKind === "misleading") {
      return `
        <div class="board-insp-card">
          <span class="meta-stamp">Explained Misleading Evidence &middot; Link ${escapeHtml(d.linkId)}</span>
          <h3 class="board-insp-title">${escapeHtml(d.evA)} &mdash; ${escapeHtml(d.evB)}</h3>
          <div class="ev-type-label">Relation: <strong>${escapeHtml(d.relation)}</strong></div>
          <p class="setting-desc">${escapeHtml(d.consequence || "")}</p>
        </div>`;
    }
    if (d.edgeKind === "validated") {
      return `
        <div class="board-insp-card">
          <span class="meta-stamp meta-stamp--emerald">Validated Proof Link &middot; ${escapeHtml(d.linkId)}</span>
          <h3 class="board-insp-title">${escapeHtml(d.evA)} &mdash; ${escapeHtml(d.evB)}</h3>
          <div class="ev-type-label">Relation: <strong>${escapeHtml(d.relation)}</strong></div>
          <p class="setting-desc">${escapeHtml(d.consequence || "")}</p>
        </div>`;
    }
    return `
      <div class="board-insp-card">
        <span class="meta-stamp">Derived Graph Association</span>
        <h3 class="board-insp-title">${escapeHtml(d.source || "")} &harr; ${escapeHtml(d.target || "")}</h3>
        <p class="setting-desc">Automatically derived from validated evidence constraints (${escapeHtml(d.relation || d.label || "")}).</p>
      </div>`;
  }

  return "";
}

export function renderBoardView(refreshDataFn) {
  const container = document.getElementById("view-board-root");
  if (!container) {
    return;
  }

  const gs = appState.gameState || {};
  const solved = Boolean(gs.solved);
  const collected = appState.collectedEvidence || [];
  const relations = gs.relation_labels || [];
  const validatedCount = (appState.connectionsData?.validated_links || []).length;
  const misleadingCount = (appState.connectionsData?.explained_misleading || []).length;
  const totalStackCount = validatedCount + misleadingCount;

  const sidebarEl = document.querySelector(".shell-sidebar");
  if (!appState.boardSidebarUserToggled && window.innerWidth <= 1400) {
    appState.boardSidebarCollapsed = true;
  }
  if (sidebarEl) {
    sidebarEl.classList.toggle("is-collapsed-by-board", Boolean(appState.boardSidebarCollapsed));
  }

  const noticeHtml = appState.boardNotice
    ? `
      <div class="loc-notice loc-notice--${appState.boardNotice.type === "error" ? "error" : "info"}" role="status">
        <span>${escapeHtml(appState.boardNotice.text)}</span>
        <button type="button" class="btn-link-muted" id="btn-dismiss-board-notice">Dismiss</button>
      </div>`
    : "";

  const connectPromptHtml =
    appState.boardConnectMode && !solved
      ? `
      <div class="board-connect-bar">
        <div>
          <strong>Connect Evidence Mode:</strong>
          ${
            !appState.boardFirstNodeId
              ? "Click the first evidence card on the board or tray."
              : !appState.boardSecondNodeId
                ? `First card selected (${escapeHtml(appState.boardFirstNodeId)}). Now click the second evidence card.`
                : `Linking <strong>${escapeHtml(appState.boardFirstNodeId)}</strong> &amp; <strong>${escapeHtml(appState.boardSecondNodeId)}</strong> — choose relationship:`
          }
        </div>
        ${
          appState.boardFirstNodeId && appState.boardSecondNodeId
            ? `<div class="board-rel-pills">
                 ${relations
                   .map(
                     (rel) => `
                     <button type="button" class="btn btn-secondary btn-compact" data-submit-rel="${escapeHtml(rel)}">
                       ${escapeHtml(rel)}
                     </button>`
                   )
                   .join("")}
               </div>`
            : ""
        }
        <button type="button" class="btn btn-ghost btn-compact" id="btn-cancel-connect">Cancel</button>
      </div>`
      : "";

  const trayCardsHtml = collected.length
    ? collected
        .map((ev) => {
          const meta = getEvidenceMeta(ev.id);
          const isPicked = appState.boardFirstNodeId === ev.id || appState.boardSecondNodeId === ev.id;
          return `
            <button type="button"
                    class="board-tray-item ${isPicked ? "is-picked" : ""}"
                    data-tray-ev="${escapeHtml(ev.id)}">
              <div class="board-tray-head">
                <span class="ev-id-pill">${escapeHtml(ev.id)}</span>
                <span class="board-tray-cat">${escapeHtml(meta.category)}</span>
              </div>
              <div class="board-tray-title">${escapeHtml(ev.title)}</div>
              <div class="board-tray-loc">${escapeHtml(ev.location_name)}</div>
            </button>`;
        })
        .join("")
    : `<p class="setting-desc" style="margin:0;">Inspect objects in Academy locations so evidence cards appear on the wall.</p>`;

  const manualBuilderHtml =
    !solved && collected.length >= 2
      ? `
      <div class="board-manual-connect">
        <div class="board-tray-heading">Pair &amp; Relation Builder</div>
        <select id="board-sel-a" class="nb-select" aria-label="First evidence">
          ${collected.map((e) => `<option value="${escapeHtml(e.id)}">${escapeHtml(e.id)} &middot; ${escapeHtml(e.title)}</option>`).join("")}
        </select>
        <select id="board-sel-b" class="nb-select" aria-label="Second evidence">
          ${collected.map((e, i) => `<option value="${escapeHtml(e.id)}" ${i === 1 ? "selected" : ""}>${escapeHtml(e.id)} &middot; ${escapeHtml(e.title)}</option>`).join("")}
        </select>
        <select id="board-sel-rel" class="nb-select" aria-label="Relationship">
          ${relations.map((r) => `<option value="${escapeHtml(r)}">${escapeHtml(r)}</option>`).join("")}
        </select>
        <button type="button" class="btn btn-primary btn-compact btn-full" id="btn-board-manual-link">
          Create Connection
        </button>
      </div>`
      : "";

  const hypDrawerHtml = appState.hypothesisFormOpen
    ? `
      <div class="board-hyp-drawer">
        <div class="board-tray-head">
          <strong>Pin Unverified Working Hypothesis</strong>
          <button type="button" class="btn-link-muted" id="btn-close-hyp-drawer">Close</button>
        </div>
        ${buildHypothesisFormHtml(
          "board-hyp",
          appState.boardSelectedElement?.kind === "node" && appState.boardSelectedElement.id.startsWith("C")
            ? appState.boardSelectedElement.id
            : "",
          appState.boardSelectedElement?.kind === "node" && appState.boardSelectedElement.id.startsWith("S")
            ? appState.boardSelectedElement.id
            : ""
        )}
        <div class="nb-stack-list" style="margin-top:12px;">
          ${buildHypothesesCardsHtml(appState.hypotheses || [], { showFocusButton: false })}
        </div>
      </div>`
    : "";

  container.innerHTML = `
    <div class="board-workspace ${appState.boardFullscreen ? "is-board-fullscreen" : ""}" id="board-workspace-wrap">
      <div class="board-header-bar">
        <div>
          <div class="shell-kicker">Detective Evidence Wall &middot; ${solved ? "Solved (Read-Only)" : "Active Synthesis"}</div>
          <h1 class="shell-title" style="font-size:1.45rem;">Evidence Board</h1>
        </div>
        <div class="board-toolbar">
          ${
            !solved
              ? `<button type="button" class="btn ${appState.boardConnectMode ? "btn-primary" : "btn-secondary"} btn-compact" id="btn-board-connect" ${collected.length < 2 ? "disabled" : ""}>
                   ${appState.boardConnectMode ? "Connecting..." : "Connect Evidence"}
                 </button>
                 <button type="button" class="btn btn-secondary btn-compact" id="btn-board-hyp-toggle" ${collected.length < 1 ? "disabled" : ""}>
                   Hypotheses (${(appState.hypotheses || []).length})
                 </button>
                 <button type="button" class="btn btn-ghost btn-compact" id="btn-board-undo" ${totalStackCount === 0 ? "disabled" : ""}>
                   Undo Link (${totalStackCount})
                 </button>`
              : `<button type="button" class="btn btn-primary btn-compact" id="btn-board-goto-resolution">
                   View Case Resolution
                 </button>`
          }
          <button type="button" class="btn btn-ghost btn-compact" id="btn-board-zoom-in" title="Zoom In">+</button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-board-zoom-out" title="Zoom Out">&minus;</button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-board-fit">Fit All</button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-board-center">Center</button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-board-reset-layout">Reset Layout</button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-board-clear-sel">Clear</button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-board-sidebar-toggle">
            ${appState.boardSidebarCollapsed ? "Show Nav" : "Hide Nav"}
          </button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-board-fullscreen">
            ${appState.boardFullscreen ? "Exit Fullscreen" : "Fullscreen"}
          </button>
        </div>
      </div>

      ${noticeHtml}
      ${connectPromptHtml}
      ${hypDrawerHtml}

      <div class="board-filter-strip">
        <div class="board-filter-left">
          <div class="nb-search-wrap" style="min-width:210px;">
            <svg class="nb-search-icon" aria-hidden="true"><use href="#icon-search"></use></svg>
            <input id="board-search-input" class="nb-input" type="search" placeholder="Search board nodes..." value="${escapeHtml(appState.boardSearch)}" />
          </div>
          <select id="board-cat-select" class="nb-select" style="width:170px;" aria-label="Filter board by category">
            <option value="all" ${appState.boardCategoryFilter === "all" ? "selected" : ""}>All Categories</option>
            <option value="Incident" ${appState.boardCategoryFilter === "Incident" ? "selected" : ""}>Incident</option>
            <option value="Suspect" ${appState.boardCategoryFilter === "Suspect" ? "selected" : ""}>Suspects</option>
            <option value="Register" ${appState.boardCategoryFilter === "Register" ? "selected" : ""}>Registers</option>
            <option value="Physical" ${appState.boardCategoryFilter === "Physical" ? "selected" : ""}>Physical</option>
            <option value="Certificate" ${appState.boardCategoryFilter === "Certificate" ? "selected" : ""}>Certificates</option>
            <option value="Photograph" ${appState.boardCategoryFilter === "Photograph" ? "selected" : ""}>Photographs</option>
            <option value="Recording" ${appState.boardCategoryFilter === "Recording" ? "selected" : ""}>Recordings</option>
          </select>
        </div>
        <div class="board-panel-toggles">
          <button type="button" class="btn btn-ghost btn-compact" id="btn-toggle-tray">
            ${appState.boardTrayCollapsed ? "Show Evidence Tray" : "Collapse Tray"}
          </button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-toggle-inspector">
            ${appState.boardInspectorCollapsed ? "Show Inspector" : "Collapse Inspector"}
          </button>
        </div>
      </div>

      <div class="board-main-grid ${appState.boardTrayCollapsed ? "no-tray" : ""} ${appState.boardInspectorCollapsed ? "no-inspector" : ""}">
        <aside class="board-tray-pane" ${appState.boardTrayCollapsed ? "hidden" : ""}>
          <div class="board-tray-heading">Pinned Evidence Tray (${collected.length})</div>
          <div class="board-tray-list">${trayCardsHtml}</div>
          ${manualBuilderHtml}
        </aside>

        <div class="board-canvas-wrap">
          <div id="board-cy" class="board-cy" aria-label="Interactive detective corkboard"></div>
          <div class="board-legend-bar" aria-label="Connection legend">
            <label class="legend-chip legend-gold">
              <input type="checkbox" data-layer-toggle="validated" ${appState.boardLayers.validated ? "checked" : ""} />
              <span class="legend-swatch"></span>Validated Proof
            </label>
            <label class="legend-chip legend-derived">
              <input type="checkbox" data-layer-toggle="derived" ${appState.boardLayers.derived ? "checked" : ""} />
              <span class="legend-swatch"></span>Derived Association
            </label>
            <label class="legend-chip legend-amber">
              <input type="checkbox" data-layer-toggle="hypotheses" ${appState.boardLayers.hypotheses ? "checked" : ""} />
              <span class="legend-swatch"></span>Hypothesis
            </label>
            <label class="legend-chip legend-crimson">
              <input type="checkbox" data-layer-toggle="contradictions" ${appState.boardLayers.contradictions ? "checked" : ""} />
              <span class="legend-swatch"></span>Contradiction
            </label>
            <label class="legend-chip legend-grey">
              <input type="checkbox" data-layer-toggle="misleading" ${appState.boardLayers.misleading ? "checked" : ""} />
              <span class="legend-swatch"></span>Misleading
            </label>
          </div>
        </div>

        <aside class="board-inspector-pane" ${appState.boardInspectorCollapsed ? "hidden" : ""}>
          ${renderInspectorHtml()}
        </aside>
      </div>
    </div>`;

  const cyContainer = document.getElementById("board-cy");
  initOrSyncBoardCy(cyContainer, {
    onDragConnectPair: (evAId, evBId) => {
      appState.boardFirstNodeId = evAId;
      appState.boardSecondNodeId = evBId;
      appState.boardSelectedElement = { kind: "node", id: evBId };
      renderBoardView(refreshDataFn);
    },
    onNodeTap: (cyNode) => {
      const id = cyNode.id();
      const d = cyNode.data();
      appState.boardInspectorCollapsed = false;
      if (appState.boardConnectMode && d.kind === "EVIDENCE" && !solved) {
        if (!appState.boardFirstNodeId) {
          appState.boardFirstNodeId = id;
          appState.boardSelectedElement = { kind: "node", id };
          renderBoardView(refreshDataFn);
          return;
        }
        if (appState.boardFirstNodeId !== id) {
          appState.boardSecondNodeId = id;
          appState.boardSelectedElement = { kind: "node", id };
          renderBoardView(refreshDataFn);
          return;
        }
      }
      appState.boardSelectedElement = { kind: "node", id };
      renderBoardView(refreshDataFn);
    },
    onEdgeTap: (cyEdge) => {
      appState.boardInspectorCollapsed = false;
      appState.boardSelectedElement = { kind: "edge", id: cyEdge.id(), data: cyEdge.data() };
      renderBoardView(refreshDataFn);
    },
    onBackgroundTap: () => {
      if (appState.boardSelectedElement || !appState.boardInspectorCollapsed) {
        appState.boardSelectedElement = null;
        appState.boardInspectorCollapsed = true;
        renderBoardView(refreshDataFn);
      }
    },
  });

  bindBoardUiEvents(refreshDataFn);
}

function bindBoardUiEvents(refreshDataFn) {
  const gs = appState.gameState || {};
  const caseId = gs.case_id || "CASE01";

  document.getElementById("btn-dismiss-board-notice")?.addEventListener("click", () => {
    setBoardNotice(null, null);
    renderBoardView(refreshDataFn);
  });

  document.getElementById("btn-board-connect")?.addEventListener("click", () => {
    appState.boardConnectMode = !appState.boardConnectMode;
    appState.boardFirstNodeId = null;
    appState.boardSecondNodeId = null;
    setBoardNotice(null, null);
    renderBoardView(refreshDataFn);
  });

  document.getElementById("btn-cancel-connect")?.addEventListener("click", () => {
    appState.boardConnectMode = false;
    appState.boardFirstNodeId = null;
    appState.boardSecondNodeId = null;
    renderBoardView(refreshDataFn);
  });

  document.querySelectorAll("[data-submit-rel]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      await handleCreateConnectionSubmit(
        appState.boardFirstNodeId,
        appState.boardSecondNodeId,
        btn.dataset.submitRel,
        refreshDataFn
      );
    });
  });

  document.getElementById("btn-board-manual-link")?.addEventListener("click", async () => {
    const evA = document.getElementById("board-sel-a")?.value;
    const evB = document.getElementById("board-sel-b")?.value;
    const rel = document.getElementById("board-sel-rel")?.value;
    if (evA && evB && rel) {
      await handleCreateConnectionSubmit(evA, evB, rel, refreshDataFn);
    }
  });

  document.getElementById("btn-board-undo")?.addEventListener("click", async () => {
    if (appState.busy || appState.gameState?.solved) {
      return;
    }
    appState.busy = true;
    try {
      const res = await api.undoConnection();
      playRegularChime();
      appState.boardSelectedElement = null;
      setBoardNotice("info", res.message || `Undid link [${res.link_id}].`);
      if (refreshDataFn) {
        await refreshDataFn();
      }
    } catch (err) {
      setBoardNotice("error", err.message);
      renderBoardView(refreshDataFn);
    } finally {
      appState.busy = false;
    }
  });

  document.getElementById("btn-board-hyp-toggle")?.addEventListener("click", () => {
    appState.hypothesisFormOpen = !appState.hypothesisFormOpen;
    renderBoardView(refreshDataFn);
  });

  document.getElementById("btn-close-hyp-drawer")?.addEventListener("click", () => {
    appState.hypothesisFormOpen = false;
    renderBoardView(refreshDataFn);
  });

  bindHypothesisForm("board-hyp", refreshDataFn, (msg) => {
    setBoardNotice("info", msg);
    renderBoardView(refreshDataFn);
  });

  document.querySelectorAll("[data-hyp-remove], [data-insp-rm-hyp]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const hid = btn.dataset.hypRemove || btn.dataset.inspRmHyp;
      appState.boardSelectedElement = null;
      await deleteHypothesis(hid, refreshDataFn, (msg) => {
        setBoardNotice("info", msg);
      });
    });
  });

  document.getElementById("btn-board-zoom-in")?.addEventListener("click", () => {
    const cy = getBoardCy();
    if (cy) {
      cy.zoom({ level: Math.min(cy.maxZoom(), cy.zoom() * 1.18), renderedPosition: { x: cy.width() / 2, y: cy.height() / 2 } });
    }
  });

  document.getElementById("btn-board-zoom-out")?.addEventListener("click", () => {
    const cy = getBoardCy();
    if (cy) {
      cy.zoom({ level: Math.max(cy.minZoom(), cy.zoom() * 0.84), renderedPosition: { x: cy.width() / 2, y: cy.height() / 2 } });
    }
  });

  document.getElementById("btn-board-fit")?.addEventListener("click", () => {
    const cy = getBoardCy();
    if (cy) {
      cy.fit(undefined, 18);
    }
  });

  document.getElementById("btn-board-center")?.addEventListener("click", () => {
    const cy = getBoardCy();
    if (!cy) {
      return;
    }
    const sel = appState.boardSelectedElement;
    if (sel?.kind === "node") {
      cy.center(cy.getElementById(sel.id));
    } else {
      cy.center();
    }
  });

  document.getElementById("btn-board-reset-layout")?.addEventListener("click", () => {
    clearSavedPositions(caseId);
    const cy = getBoardCy();
    if (cy) {
      const nodes = (appState.graphData?.nodes || []);
      const positions = computeInitialNodePositions(nodes, appState.collectedEvidence || []);
      cy.nodes().forEach((n) => {
        const p = positions[n.id()];
        if (p) {
          n.position(p);
          saveNodePosition(caseId, n.id(), p);
        }
      });
      cy.fit(undefined, 36);
    }
  });

  document.getElementById("btn-board-clear-sel")?.addEventListener("click", () => {
    appState.boardSelectedElement = null;
    appState.boardHighlightNeighbors = false;
    appState.boardInspectorCollapsed = true;
    appState.boardSearch = "";
    appState.boardCategoryFilter = "all";
    renderBoardView(refreshDataFn);
  });

  document.getElementById("btn-board-sidebar-toggle")?.addEventListener("click", () => {
    appState.boardSidebarUserToggled = true;
    appState.boardSidebarCollapsed = !appState.boardSidebarCollapsed;
    renderBoardView(refreshDataFn);
  });

  document.getElementById("btn-board-fullscreen")?.addEventListener("click", async () => {
    appState.boardFullscreen = !appState.boardFullscreen;
    const wrap = document.getElementById("board-workspace-wrap");
    if (appState.boardFullscreen && wrap?.requestFullscreen) {
      try {
        await wrap.requestFullscreen();
      } catch (_) {}
    } else if (!appState.boardFullscreen && document.fullscreenElement && document.exitFullscreen) {
      try {
        await document.exitFullscreen();
      } catch (_) {}
    }
    renderBoardView(refreshDataFn);
  });

  document.getElementById("btn-toggle-tray")?.addEventListener("click", () => {
    appState.boardTrayCollapsed = !appState.boardTrayCollapsed;
    renderBoardView(refreshDataFn);
  });

  document.getElementById("btn-toggle-inspector")?.addEventListener("click", () => {
    appState.boardInspectorCollapsed = !appState.boardInspectorCollapsed;
    renderBoardView(refreshDataFn);
  });

  document.getElementById("btn-board-goto-resolution")?.addEventListener("click", () => {
    showShellView("resolution");
  });

  const searchEl = document.getElementById("board-search-input");
  if (searchEl) {
    searchEl.addEventListener("input", (ev) => {
      appState.boardSearch = ev.target.value;
      applyBoardVisualFilters();
    });
  }

  document.getElementById("board-cat-select")?.addEventListener("change", (ev) => {
    appState.boardCategoryFilter = ev.target.value;
    applyBoardVisualFilters();
  });

  document.querySelectorAll("[data-layer-toggle]").forEach((cb) => {
    cb.addEventListener("change", () => {
      appState.boardLayers[cb.dataset.layerToggle] = cb.checked;
      renderBoardView(refreshDataFn);
    });
  });

  document.querySelectorAll("[data-tray-ev]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const evId = btn.dataset.trayEv;
      if (appState.boardConnectMode && !appState.gameState?.solved) {
        if (!appState.boardFirstNodeId) {
          appState.boardFirstNodeId = evId;
        } else if (appState.boardFirstNodeId !== evId) {
          appState.boardSecondNodeId = evId;
        }
      }
      appState.boardSelectedElement = { kind: "node", id: evId };
      appState.boardInspectorCollapsed = false;
      renderBoardView(refreshDataFn);
      const cy = getBoardCy();
      if (cy) {
        const node = cy.getElementById(evId);
        if (node && node.nonempty()) {
          cy.animate({ center: { eles: node } }, { duration: appState.settings.reducedMotion ? 0 : 200 });
        }
      }
    });
  });

  document.querySelectorAll("[data-insp-open-modal]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const ev = (appState.collectedEvidence || []).find((e) => e.id === btn.dataset.inspOpenModal);
      if (ev) {
        openCollectedEvidenceModal(ev);
      }
    });
  });

  document.querySelectorAll("[data-insp-start-link]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.boardConnectMode = true;
      appState.boardFirstNodeId = btn.dataset.inspStartLink;
      appState.boardSecondNodeId = null;
      renderBoardView(refreshDataFn);
    });
  });

  document.querySelectorAll("[data-insp-interrogate]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      await openInterrogationForSuspect(btn.dataset.inspInterrogate, refreshDataFn);
    });
  });

  document.getElementById("btn-insp-toggle-neighbors")?.addEventListener("click", () => {
    appState.boardHighlightNeighbors = !appState.boardHighlightNeighbors;
    renderBoardView(refreshDataFn);
  });
}
