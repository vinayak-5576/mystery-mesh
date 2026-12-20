/* Cytoscape.js graph assembly, visual semantics, search/filter & node interactions. */
import { appState } from "./state.js?v=5d";
import {
  buildEvidenceCardSvgUri,
  computeInitialNodePositions,
  loadSavedPositions,
  saveNodePosition,
} from "./board-layout.js?v=5d";
import { getEvidenceMeta, getSuspectPortrait } from "./utils.js?v=5d";

let cyInstance = null;

export function getBoardCy() {
  return cyInstance;
}

export function destroyBoardCy() {
  if (cyInstance) {
    cyInstance.destroy();
    cyInstance = null;
  }
}

/* Assemble backend-authoritative graph nodes + separated presentation overlays (NO client deduction). */
export function buildBoardElements() {
  const graph = appState.graphData || { nodes: [], edges: [] };
  const collected = appState.collectedEvidence || [];
  const suspects = appState.suspects || [];
  const connections = appState.connectionsData || { validated_links: [], explained_misleading: [] };
  const hypotheses = appState.hypotheses || [];
  const contradictions = appState.contradictionsData?.confirmed || [];
  const caseId = appState.gameState?.case_id || "CASE01";

  const nodes = graph.nodes || [];
  const computedPos = computeInitialNodePositions(nodes, collected);
  const savedPos = loadSavedPositions(caseId);
  const layers = appState.boardLayers;

  const elements = [];

  nodes.forEach((n) => {
    const pos = savedPos[n.id] || computedPos[n.id] || { x: 400, y: 300 };
    if (n.type === "INCIDENT") {
      elements.push({
        group: "nodes",
        data: {
          id: n.id,
          kind: "INCIDENT",
          category: "Incident",
          label: appState.gameState?.title || n.name,
          fullName: n.name,
          bgImage: "assets/images/case01-chime-cover.jpg",
          locationName: "Case Briefing",
        },
        position: pos,
      });
    } else if (n.type === "SUSPECT") {
      const sObj = suspects.find((s) => s.id === n.id) || {};
      const statusParts = [];
      if (sObj.interviewed) {
        statusParts.push("Interviewed");
      }
      if (sObj.confronted) {
        statusParts.push("Confronted");
      }
      const badgeLine = statusParts.length ? `\n${statusParts.join(" · ")}` : "\nPerson of Interest";
      elements.push({
        group: "nodes",
        data: {
          id: n.id,
          kind: "SUSPECT",
          category: "Suspect",
          label: `${sObj.name || n.name} (${sObj.role || ""})${badgeLine}`,
          fullName: sObj.name || n.name,
          role: sObj.role || "",
          interviewed: Boolean(sObj.interviewed),
          confronted: Boolean(sObj.confronted),
          bgImage: getSuspectPortrait(n.id),
        },
        position: pos,
      });
    } else {
      const fullEv = collected.find((e) => e.id === n.id);
      const meta = getEvidenceMeta(n.id);
      elements.push({
        group: "nodes",
        data: {
          id: n.id,
          kind: "EVIDENCE",
          category: meta.category,
          label: "",
          fullName: fullEv?.title || n.name,
          locationId: fullEv?.location_id || "",
          locationName: fullEv?.location_name || "",
          text: fullEv?.text || "",
          initialPos: computedPos[n.id] || pos,
          bgImage: buildEvidenceCardSvgUri(n, fullEv),
        },
        position: pos,
      });
    }
  });

  /* 1. Manually validated evidence-pair threads (A, B, C, D) in solid antique gold. */
  if (layers.validated) {
    (connections.validated_links || []).forEach((lnk) => {
      elements.push({
        group: "edges",
        data: {
          id: `val-${lnk.id}`,
          source: lnk.evidence_a_id,
          target: lnk.evidence_b_id,
          edgeKind: "validated",
          linkId: lnk.id,
          label: `[${lnk.id}] ${lnk.relation}`,
          consequence: lnk.consequence,
          relation: lnk.relation,
          evA: lnk.evidence_a_id,
          evB: lnk.evidence_b_id,
        },
      });
    });
  }

  /* 2. Explained misleading evidence pairs (E) in muted grey. */
  if (layers.misleading) {
    (connections.explained_misleading || []).forEach((lnk) => {
      elements.push({
        group: "edges",
        data: {
          id: `mis-${lnk.id}`,
          source: lnk.evidence_a_id,
          target: lnk.evidence_b_id,
          edgeKind: "misleading",
          linkId: lnk.id,
          label: `[${lnk.id}] Misleading (${lnk.relation})`,
          consequence: lnk.consequence,
          relation: lnk.relation,
          evA: lnk.evidence_a_id,
          evB: lnk.evidence_b_id,
        },
      });
    });
  }

  /* 3. Automatically derived suspect & incident associations from C graph (subtle secondary lines). */
  if (layers.derived) {
    const manualPairSet = new Set();
    [...(connections.validated_links || []), ...(connections.explained_misleading || [])].forEach((lnk) => {
      const k1 = `${lnk.evidence_a_id}|${lnk.evidence_b_id}`;
      const k2 = `${lnk.evidence_b_id}|${lnk.evidence_a_id}`;
      manualPairSet.add(k1);
      manualPairSet.add(k2);
    });

    (graph.edges || []).forEach((e, idx) => {
      const key = `${e.from}|${e.to}`;
      if (manualPairSet.has(key)) {
        return;
      }
      elements.push({
        group: "edges",
        data: {
          id: `drv-${idx}-${e.from}-${e.to}`,
          source: e.from,
          target: e.to,
          edgeKind: "derived",
          label: e.label,
          relation: e.label,
        },
      });
    });
  }

  /* 4. Separate Hypothesis overlay (dashed amber, never affects C deductions). */
  if (layers.hypotheses) {
    hypotheses.forEach((h) => {
      elements.push({
        group: "edges",
        data: {
          id: `hyp-${h.id}`,
          source: h.evidence_id,
          target: h.suspect_id,
          edgeKind: "hypothesis",
          hypothesisId: h.id,
          label: `H${String(h.id).padStart(2, "0")} Unverified`,
          note: h.note,
          evidenceId: h.evidence_id,
          suspectId: h.suspect_id,
        },
      });
    });
  }

  /* 5. Separate Contradiction overlay (crimson threads from contradicting record to suspect). */
  if (layers.contradictions) {
    contradictions.forEach((c) => {
      elements.push({
        group: "edges",
        data: {
          id: `con-${c.id}`,
          source: c.evidence_id,
          target: c.suspect_id,
          edgeKind: "contradiction",
          contradictionId: c.id,
          label: `[${c.id}] Contradiction`,
          claimSummary: c.claim_summary,
          findingText: c.finding_text,
          evidenceId: c.evidence_id,
          suspectId: c.suspect_id,
        },
      });
    });
  }

  return elements;
}

const BOARD_STYLE = [
  {
    selector: 'node[kind="INCIDENT"]',
    style: {
      shape: "rectangle",
      width: 158,
      height: 102,
      "background-image": "data(bgImage)",
      "background-fit": "cover",
      "background-color": "#141820",
      "border-width": 2,
      "border-color": "#C9A96E",
      label: "data(label)",
      "text-valign": "bottom",
      "text-halign": "center",
      "text-margin-y": 8,
      "font-family": "Cinzel, Georgia, serif",
      "font-size": 12,
      "font-weight": 600,
      color: "#DFC38D",
      "text-background-color": "#0B1018",
      "text-background-opacity": 0.9,
      "text-background-padding": "4px",
      "text-border-width": 1,
      "text-border-color": "#8A7144",
      "text-border-opacity": 0.65,
    },
  },
  {
    selector: 'node[kind="SUSPECT"]',
    style: {
      shape: "rectangle",
      width: 96,
      height: 118,
      "background-image": "data(bgImage)",
      "background-fit": "cover",
      "background-position-y": "15%",
      "background-color": "#141820",
      "border-width": 2,
      "border-color": "#C9A96E",
      label: "data(label)",
      "text-valign": "bottom",
      "text-halign": "center",
      "text-margin-y": 7,
      "text-wrap": "wrap",
      "text-max-width": 145,
      "font-family": "Inter, sans-serif",
      "font-size": 12,
      "font-weight": 500,
      color: "#F3ECE0",
      "text-background-color": "#0B1018",
      "text-background-opacity": 0.94,
      "text-background-padding": "5px",
      "text-border-width": 1,
      "text-border-color": "#8A7144",
      "text-border-opacity": 0.55,
    },
  },
  {
    selector: 'node[kind="SUSPECT"][?confronted]',
    style: {
      "border-color": "#A63C49",
      "border-width": 2.5,
    },
  },
  {
    selector: 'node[kind="EVIDENCE"]',
    style: {
      shape: "rectangle",
      width: 168,
      height: 96,
      "background-image": "data(bgImage)",
      "background-fit": "contain",
      "background-opacity": 0,
      "border-width": 0,
      "border-color": "transparent",
    },
  },
  {
    selector: "node.is-picked-first",
    style: {
      "border-width": 3,
      "border-color": "#F7F0DE",
      "overlay-color": "#DFC38D",
      "overlay-opacity": 0.18,
    },
  },
  {
    selector: "node:selected",
    style: {
      "border-width": 3,
      "border-color": "#F7F0DE",
      "overlay-color": "#C9A96E",
      "overlay-opacity": 0.14,
    },
  },
  {
    selector: 'edge[edgeKind="validated"]',
    style: {
      "line-color": "#DFC38D",
      "line-style": "solid",
      width: 3.4,
      "curve-style": "bezier",
      label: "data(label)",
      "font-family": "Inter, sans-serif",
      "font-size": 11,
      "font-weight": 600,
      color: "#F7E7C4",
      "text-background-color": "#0B1018",
      "text-background-opacity": 0.95,
      "text-background-padding": "4px",
      "text-border-width": 1,
      "text-border-color": "#C9A96E",
      "text-border-opacity": 0.72,
    },
  },
  {
    selector: 'edge[edgeKind="derived"]',
    style: {
      "line-color": "#A38858",
      "line-style": "dotted",
      width: 2.1,
      opacity: 0.85,
      "curve-style": "bezier",
      label: "data(label)",
      "font-family": "Inter, sans-serif",
      "font-size": 9.5,
      color: "#D0C6B4",
      "text-background-color": "#0B1018",
      "text-background-opacity": 0.9,
      "text-background-padding": "3px",
    },
  },
  {
    selector: 'edge[edgeKind="hypothesis"]',
    style: {
      "line-color": "#D99B38",
      "line-style": "dashed",
      "line-dash-pattern": [7, 5],
      width: 2.4,
      "curve-style": "unbundled-bezier",
      "control-point-distances": [36],
      "control-point-weights": [0.5],
      "target-arrow-shape": "triangle",
      "target-arrow-color": "#D99B38",
      label: "data(label)",
      "font-family": "Inter, sans-serif",
      "font-size": 9.5,
      color: "#F0C374",
      "text-background-color": "#0B1018",
      "text-background-opacity": 0.92,
      "text-background-padding": "3px",
    },
  },
  {
    selector: 'edge[edgeKind="contradiction"]',
    style: {
      "line-color": "#B84452",
      "line-style": "solid",
      width: 2.6,
      "curve-style": "unbundled-bezier",
      "control-point-distances": [-34],
      "control-point-weights": [0.5],
      "target-arrow-shape": "vee",
      "target-arrow-color": "#B84452",
      label: "data(label)",
      "font-family": "Inter, sans-serif",
      "font-size": 9.5,
      color: "#F4C3C8",
      "text-background-color": "#1E0F12",
      "text-background-opacity": 0.94,
      "text-background-padding": "3px",
    },
  },
  {
    selector: 'edge[edgeKind="misleading"]',
    style: {
      "line-color": "#7A828E",
      "line-style": "dotted",
      width: 2.4,
      "curve-style": "bezier",
      label: "data(label)",
      "font-family": "Inter, sans-serif",
      "font-size": 9.5,
      color: "#B4BAC4",
      "text-background-color": "#0B1018",
      "text-background-opacity": 0.9,
      "text-background-padding": "3px",
    },
  },
  {
    selector: "edge:selected, edge.is-selected-thread",
    style: {
      "line-color": "#F7F0DE",
      "target-arrow-color": "#F7F0DE",
      width: 4.2,
      opacity: 1,
      "z-index": 20,
      color: "#FFFFFF",
    },
  },
  {
    selector: ".is-dimmed",
    style: {
      opacity: 0.18,
    },
  },
  {
    selector: "edge.is-new-thread",
    style: {
      "line-color": "#F7F0DE",
      width: 5,
    },
  },
];

export function initOrSyncBoardCy(containerEl, handlers) {
  if (!containerEl || typeof window.cytoscape !== "function") {
    return null;
  }

  const elements = buildBoardElements();
  const caseId = appState.gameState?.case_id || "CASE01";

  destroyBoardCy();

  cyInstance = window.cytoscape({
    container: containerEl,
    elements,
    style: BOARD_STYLE,
    layout: { name: "preset" },
    minZoom: 0.35,
    maxZoom: 2.1,
    wheelSensitivity: 0.25,
    boxSelectionEnabled: false,
  });

  cyInstance.on("dragfree", "node", (ev) => {
    const n = ev.target;
    if (appState.boardConnectMode && n.data("kind") === "EVIDENCE" && !appState.gameState?.solved) {
      const dropPos = n.position();
      const targetEv = cyInstance.nodes('[kind="EVIDENCE"]').filter((other) => {
        if (other.id() === n.id()) {
          return false;
        }
        const bb = other.boundingBox();
        return (
          dropPos.x >= bb.x1 &&
          dropPos.x <= bb.x2 &&
          dropPos.y >= bb.y1 &&
          dropPos.y <= bb.y2
        );
      });
      if (targetEv.nonempty()) {
        const dest = targetEv.first();
        const restorePos = loadSavedPositions(caseId)[n.id()] || n.data("initialPos");
        if (restorePos) {
          n.position(restorePos);
        }
        if (handlers?.onDragConnectPair) {
          handlers.onDragConnectPair(n.id(), dest.id());
        }
        return;
      }
    }
    saveNodePosition(caseId, n.id(), n.position());
  });

  cyInstance.on("tap", "node", (ev) => {
    if (handlers?.onNodeTap) {
      handlers.onNodeTap(ev.target);
    }
  });

  cyInstance.on("tap", "edge", (ev) => {
    if (handlers?.onEdgeTap) {
      handlers.onEdgeTap(ev.target);
    }
  });

  cyInstance.on("tap", (ev) => {
    if (ev.target === cyInstance && handlers?.onBackgroundTap) {
      handlers.onBackgroundTap();
    }
  });

  applyBoardVisualFilters();
  cyInstance.fit(undefined, 18);
  return cyInstance;
}

export function applyBoardVisualFilters() {
  if (!cyInstance) {
    return;
  }
  const search = (appState.boardSearch || "").trim().toLowerCase();
  const cat = appState.boardCategoryFilter || "all";
  const selected = appState.boardSelectedElement;
  const highlightNeighbors = appState.boardHighlightNeighbors;

  cyInstance.batch(() => {
    cyInstance.elements().removeClass("is-dimmed is-picked-first is-selected-thread");

    if (appState.boardFirstNodeId) {
      cyInstance.getElementById(appState.boardFirstNodeId).addClass("is-picked-first");
    }

    if (selected?.kind === "edge") {
      cyInstance.getElementById(selected.id).addClass("is-selected-thread");
    }

    const matchingNodes = cyInstance.nodes().filter((n) => {
      const d = n.data();
      if (cat !== "all" && d.category !== cat) {
        return false;
      }
      if (search) {
        const hay = `${d.id} ${d.fullName || ""} ${d.label || ""} ${d.locationName || ""} ${d.text || ""}`.toLowerCase();
        if (!hay.includes(search)) {
          return false;
        }
      }
      return true;
    });

    if (search || cat !== "all") {
      cyInstance.nodes().difference(matchingNodes).addClass("is-dimmed");
      cyInstance.edges().forEach((e) => {
        if (e.source().hasClass("is-dimmed") || e.target().hasClass("is-dimmed")) {
          e.addClass("is-dimmed");
        }
      });
    }

    if (highlightNeighbors && selected?.kind === "node") {
      const targetNode = cyInstance.getElementById(selected.id);
      if (targetNode && targetNode.nonempty()) {
        const hood = targetNode.closedNeighborhood();
        cyInstance.elements().difference(hood).addClass("is-dimmed");
      }
    }
  });
}

export function pulseNewEdgeAnimation(edgeId) {
  if (!cyInstance || appState.settings.reducedMotion) {
    return;
  }
  const edge = cyInstance.getElementById(edgeId);
  if (edge && edge.nonempty()) {
    edge.addClass("is-new-thread");
    setTimeout(() => {
      if (cyInstance && edge.inside()) {
        edge.removeClass("is-new-thread");
      }
    }, 900);
  }
}
