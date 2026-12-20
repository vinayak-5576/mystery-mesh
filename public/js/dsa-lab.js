/* DSA Laboratory Shell: Mode Guard, 9 Visualiser Modules & Faculty Presentation Mode. */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { playRegularChime } from "./audio.js?v=5d";
import { openModal, closeModal, showShellView } from "./navigation.js?v=5d";
import { attachPresentationKeyShortcuts, stopAnimationTimer } from "./dsa-player.js?v=5d";
import {
  destroyLabCy,
  renderAdjacencyModule,
  renderBfsModule,
  renderDfsModule,
  renderGraphExplorer,
} from "./dsa-graphs.js?v=5d";
import {
  renderCandidatesModule,
  renderExpressionModule,
  renderHashModule,
  renderStackModule,
} from "./dsa-structures.js?v=5d";
import { destroyWhatIfCy, renderWhatIfModule } from "./whatif.js?v=5d";
import { escapeHtml } from "./utils.js?v=5d";

const LAB_MODULES = [
  { id: "graph", label: "Graph Explorer", short: "1. Graph" },
  { id: "bfs", label: "BFS & Circular Queue", short: "2. BFS & Queue" },
  { id: "dfs", label: "DFS & Components", short: "3. DFS" },
  { id: "hash", label: "Hash Table", short: "4. Hash Table" },
  { id: "stack", label: "History Stack", short: "5. Stack" },
  { id: "adjacency", label: "Adjacency Lists", short: "6. Adjacency Lists" },
  { id: "expression", label: "Expression Tree", short: "7. Expr Tree" },
  { id: "candidates", label: "Candidate Matrix", short: "8. Candidates" },
  { id: "whatif", label: "What-if Analysis", short: "9. What-if" },
];

const FACULTY_DEMO_STEPS = [
  {
    mod: "hash",
    title: "1. Double Hashing Collision",
    note: "Shows C prime-capacity HashTable resolving ACT_ARCHIVE_DRAWER via h1=51, h2=55 -> probe 51 -> 47.",
    action: async () => {
      appState.dsaData.hashQuery = "ACT_ARCHIVE_DRAWER";
    },
  },
  {
    mod: "adjacency",
    title: "2. Undirected Graph Adjacency Lists",
    note: "Demonstrates symmetric (u->v) and (v->u) singly linked GraphAdjNode lists in C.",
    action: async () => {
      appState.dsaData.adjSelectedId = "C03";
    },
  },
  {
    mod: "bfs",
    title: "3. BFS Shortest Path (C03 -> C04 -> S02)",
    note: "Demonstrates C CircularQueue enqueue/dequeue and shortest path reconstruction.",
    action: async () => {
      appState.dsaData.bfsSource = "C03";
      appState.dsaData.bfsDest = "S02";
      appState.dsaData.bfs = null;
    },
  },
  {
    mod: "dfs",
    title: "4. DFS & Connected Components",
    note: "Demonstrates recursive DFS backtracking and separate component detection (such as Scarf C08-C09).",
    action: async () => {
      appState.dsaData.dfs = null;
    },
  },
  {
    mod: "stack",
    title: "5. History Stack & LIFO Undo",
    note: "Shows bounded C HistoryStack (top pointer, push/pop, and isolated stack sandbox).",
    action: async () => {},
  },
  {
    mod: "expression",
    title: "6. Binary Expression Tree (A B AND C D OR AND)",
    note: "Animates postfix parser stack build and postorder logical proof evaluation.",
    action: async () => {},
  },
  {
    mod: "candidates",
    title: "7. Progressive Candidate Intersection",
    note: "Demonstrates suspect elimination matrix narrowing candidates using C SuspectSet.",
    action: async () => {},
  },
  {
    mod: "whatif",
    title: "8. Post-Solution What-if Sandbox",
    note: "Tests counterfactual removal/restoration of links C and D without overwriting solved state.",
    action: async () => {},
  },
];

let pendingEnterTargetModule = "graph";

export async function enterDsaLabSafely(targetModule = "graph", refreshDataFn) {
  pendingEnterTargetModule = targetModule || "graph";
  if (appState.gameState?.mode === "dsa_lab" || appState.dsaWarningAccepted) {
    if (appState.gameState?.mode !== "dsa_lab") {
      await api.setMode("dsa_lab");
      if (refreshDataFn) {
        await refreshDataFn();
      }
    }
    appState.dsaActiveModule = pendingEnterTargetModule;
    showShellView("dsa", true, pendingEnterTargetModule);
    await renderDsaLabView(refreshDataFn);
    return;
  }

  openModal("modal-dsa-warning");
}

export async function confirmAndEnterDsaLab(refreshDataFn) {
  closeModal("modal-dsa-warning");
  appState.dsaWarningAccepted = true;
  if (appState.gameState?.mode !== "dsa_lab") {
    await api.setMode("dsa_lab");
    if (refreshDataFn) {
      await refreshDataFn();
    }
  }
  appState.dsaActiveModule = pendingEnterTargetModule || "graph";
  playRegularChime();
  showShellView("dsa", true, appState.dsaActiveModule);
  await renderDsaLabView(refreshDataFn);
}

export async function exitDsaLabToPlayer(refreshDataFn) {
  stopAnimationTimer();
  destroyLabCy();
  destroyWhatIfCy();
  appState.dsaPresentationMode = false;
  appState.dsaDemoActive = false;

  if (document.fullscreenElement && document.exitFullscreen) {
    try {
      await document.exitFullscreen();
    } catch (_) {}
  }

  if (appState.gameState?.whatif_active) {
    try {
      await api.exitWhatIf();
      appState.dsaData.whatif = null;
    } catch (_) {}
  }

  if (appState.gameState?.mode === "dsa_lab") {
    await api.setMode("player");
  }
  if (refreshDataFn) {
    await refreshDataFn();
  }
  showShellView("overview");
}

export async function renderDsaLabView(refreshDataFn) {
  const container = document.getElementById("view-dsa-root");
  if (!container) {
    return;
  }

  if (appState.gameState?.mode !== "dsa_lab") {
    /* Protect DSA Lab endpoints behind explicit mode activation if directly navigated by hash. */
    container.innerHTML = `
      <div class="shell-panel">
        <span class="meta-stamp meta-stamp--wine" style="margin-bottom:10px;">DSA Lab Mode Confirmation Required</span>
        <h1 class="shell-title" style="font-size:1.5rem;">Enter Interactive DSA Laboratory?</h1>
        <p class="setting-desc" style="max-width:65ch;">
          Enabling DSA Lab Mode calls <code>POST /api/mode {"mode": "dsa_lab"}</code> on the C backend and reveals internal candidate intersections, hash probing traces, graph indices, and proof expressions. Your investigation progress is preserved and can be returned to Player Mode at any time.
        </p>
        <div class="ws-top-actions" style="margin-top:14px;">
          <button type="button" class="btn btn-primary" id="btn-dsa-inline-enter">Enter DSA Lab Mode</button>
          <button type="button" class="btn btn-ghost" id="btn-dsa-inline-cancel">Return to Overview</button>
        </div>
      </div>`;
    document.getElementById("btn-dsa-inline-enter")?.addEventListener("click", () =>
      confirmAndEnterDsaLab(refreshDataFn)
    );
    document.getElementById("btn-dsa-inline-cancel")?.addEventListener("click", () =>
      showShellView("overview")
    );
    return;
  }

  const activeMod = appState.dsaActiveModule || "graph";
  const sidebarEl = document.querySelector(".shell-sidebar");
  if (sidebarEl) {
    sidebarEl.classList.toggle("is-collapsed-by-board", Boolean(appState.dsaPresentationMode));
  }

  const tabsHtml = LAB_MODULES.map(
    (m) => `
    <button type="button"
            class="dsa-mod-tab ${activeMod === m.id ? "is-active" : ""} ${m.id === "whatif" && !appState.gameState?.solved ? "is-locked-mod" : ""}"
            data-dsa-mod="${m.id}">
      ${escapeHtml(m.short)}
    </button>`
  ).join("");

  const curDemo = FACULTY_DEMO_STEPS[appState.dsaDemoIndex] || FACULTY_DEMO_STEPS[0];
  const demoBannerHtml = appState.dsaDemoActive
    ? `
      <div class="dsa-demo-banner">
        <div>
          <div class="dsa-op-kicker">Faculty 5-Minute Guided Demonstration (${appState.dsaDemoIndex + 1} / ${FACULTY_DEMO_STEPS.length})</div>
          <strong>${escapeHtml(curDemo.title)}</strong> &mdash; <span>${escapeHtml(curDemo.note)}</span>
        </div>
        <div class="dsa-player-btns">
          <button type="button" class="btn btn-ghost btn-compact" id="btn-demo-prev" ${appState.dsaDemoIndex <= 0 ? "disabled" : ""}>&larr; Prev Topic</button>
          <button type="button" class="btn btn-primary btn-compact" id="btn-demo-next" ${appState.dsaDemoIndex >= FACULTY_DEMO_STEPS.length - 1 ? "disabled" : ""}>Next Topic &rarr;</button>
          <button type="button" class="btn btn-ghost btn-compact" id="btn-demo-close">End Demo</button>
        </div>
      </div>`
    : "";

  container.innerHTML = `
    <div class="dsa-lab-wrap ${appState.dsaPresentationMode ? "is-presentation-mode" : ""}" id="dsa-lab-root-wrap">
      <div class="dsa-top-bar">
        <div>
          <div class="shell-kicker">C11 Data Structures &amp; Algorithms Visualization Lab</div>
          <h1 class="shell-title" style="font-size:1.45rem;">MysteryMesh Algorithmic Workbench</h1>
        </div>
        <div class="dsa-top-controls">
          <button type="button" class="btn btn-secondary btn-compact" id="btn-dsa-demo-start">
            ${appState.dsaDemoActive ? "Restart 5-Min Demo" : "Guided 5-Min Demo"}
          </button>
          <button type="button" class="btn btn-secondary btn-compact" id="btn-dsa-pres-toggle" title="Shortcut: F / Esc">
            ${appState.dsaPresentationMode ? "Exit Presentation Mode" : "Presentation Mode"}
          </button>
          <button type="button" class="btn btn-wine btn-compact" id="btn-dsa-exit-player">
            Exit to Player Mode
          </button>
        </div>
      </div>

      ${demoBannerHtml}

      <nav class="dsa-tabs-strip" role="tablist" aria-label="DSA Visualisation Modules">
        ${tabsHtml}
      </nav>

      <div id="dsa-module-stage" class="dsa-module-stage">
        <div class="shell-panel"><p class="setting-desc">Loading real C execution trace...</p></div>
      </div>
    </div>`;

  bindLabChromeEvents(refreshDataFn);

  const stage = document.getElementById("dsa-module-stage");
  const switchDemoOrTab = async (delta) => {
    if (appState.dsaDemoActive) {
      const nextIdx = Math.max(0, Math.min(FACULTY_DEMO_STEPS.length - 1, appState.dsaDemoIndex + delta));
      if (nextIdx !== appState.dsaDemoIndex) {
        appState.dsaDemoIndex = nextIdx;
        const step = FACULTY_DEMO_STEPS[nextIdx];
        await step.action();
        appState.dsaActiveModule = step.mod;
        showShellView("dsa", true, step.mod);
        await renderDsaLabView(refreshDataFn);
      }
      return;
    }
    const unlockedMods = LAB_MODULES.filter((m) => m.id !== "whatif" || appState.gameState?.solved);
    const curIdx = unlockedMods.findIndex((m) => m.id === activeMod);
    if (curIdx >= 0) {
      const nxt = unlockedMods[(curIdx + delta + unlockedMods.length) % unlockedMods.length];
      appState.dsaActiveModule = nxt.id;
      showShellView("dsa", true, nxt.id);
      await renderDsaLabView(refreshDataFn);
    }
  };

  const hooks = {
    next: () => switchDemoOrTab(1),
    prev: () => switchDemoOrTab(-1),
    togglePresentation: async () => {
      appState.dsaPresentationMode = !appState.dsaPresentationMode;
      const wrap = document.getElementById("dsa-lab-root-wrap");
      if (appState.dsaPresentationMode && wrap?.requestFullscreen) {
        try {
          await wrap.requestFullscreen();
        } catch (_) {}
      } else if (!appState.dsaPresentationMode && document.fullscreenElement && document.exitFullscreen) {
        try {
          await document.exitFullscreen();
        } catch (_) {}
      }
      renderDsaLabView(refreshDataFn);
    },
    exitPresentation: async () => {
      appState.dsaPresentationMode = false;
      if (document.fullscreenElement && document.exitFullscreen) {
        try {
          await document.exitFullscreen();
        } catch (_) {}
      }
      renderDsaLabView(refreshDataFn);
    },
  };

  /* Register global Presentation & Arrow shortcuts even on static/diagram tabs */
  attachPresentationKeyShortcuts(hooks);

  try {
    if (activeMod === "graph") {
      await renderGraphExplorer(stage, hooks);
    } else if (activeMod === "bfs") {
      await renderBfsModule(stage, hooks);
    } else if (activeMod === "dfs") {
      await renderDfsModule(stage, hooks);
    } else if (activeMod === "hash") {
      await renderHashModule(stage, hooks);
    } else if (activeMod === "stack") {
      await renderStackModule(stage, refreshDataFn);
    } else if (activeMod === "adjacency") {
      await renderAdjacencyModule(stage);
    } else if (activeMod === "expression") {
      await renderExpressionModule(stage, hooks);
    } else if (activeMod === "candidates") {
      await renderCandidatesModule(stage, hooks);
    } else if (activeMod === "whatif") {
      await renderWhatIfModule(stage, refreshDataFn);
    }
  } catch (err) {
    stage.innerHTML = `<div class="loc-notice loc-notice--error">${escapeHtml(err.message)}</div>`;
  }
}

function bindLabChromeEvents(refreshDataFn) {
  document.querySelectorAll("[data-dsa-mod]").forEach((btn) => {
    btn.addEventListener("click", () => {
      stopAnimationTimer();
      appState.dsaActiveModule = btn.dataset.dsaMod;
      showShellView("dsa", true, appState.dsaActiveModule);
      renderDsaLabView(refreshDataFn);
    });
  });

  document.getElementById("btn-dsa-exit-player")?.addEventListener("click", () =>
    exitDsaLabToPlayer(refreshDataFn)
  );

  document.getElementById("btn-dsa-pres-toggle")?.addEventListener("click", async () => {
    appState.dsaPresentationMode = !appState.dsaPresentationMode;
    const wrap = document.getElementById("dsa-lab-root-wrap");
    if (appState.dsaPresentationMode && wrap?.requestFullscreen) {
      try {
        await wrap.requestFullscreen();
      } catch (_) {}
    } else if (!appState.dsaPresentationMode && document.fullscreenElement && document.exitFullscreen) {
      try {
        await document.exitFullscreen();
      } catch (_) {}
    }
    renderDsaLabView(refreshDataFn);
  });

  const runDemoStep = async (index) => {
    const safeIdx = Math.max(0, Math.min(FACULTY_DEMO_STEPS.length - 1, index));
    appState.dsaDemoActive = true;
    appState.dsaDemoIndex = safeIdx;
    const step = FACULTY_DEMO_STEPS[safeIdx];
    await step.action();
    appState.dsaActiveModule = step.mod;
    showShellView("dsa", true, step.mod);
    await renderDsaLabView(refreshDataFn);
  };

  document.getElementById("btn-dsa-demo-start")?.addEventListener("click", () => runDemoStep(0));
  document.getElementById("btn-demo-prev")?.addEventListener("click", () =>
    runDemoStep(appState.dsaDemoIndex - 1)
  );
  document.getElementById("btn-demo-next")?.addEventListener("click", () =>
    runDemoStep(appState.dsaDemoIndex + 1)
  );
  document.getElementById("btn-demo-close")?.addEventListener("click", () => {
    appState.dsaDemoActive = false;
    renderDsaLabView(refreshDataFn);
  });
}
