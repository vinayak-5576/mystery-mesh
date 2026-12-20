import { api } from "./api.js?v=5d";
import { appState, hasActiveProgress, resetTransientUiState, saveSettings } from "./state.js?v=5d";
import { playRegularChime, playThirteenthChime, toggleSound } from "./audio.js?v=5d";
import {
  openModal,
  closeModal,
  parseRouteFromHash,
  showScreen,
  showShellView,
} from "./navigation.js?v=5d";
import { renderLocationsView } from "./locations.js?v=5d";
import { renderSuspectsView } from "./suspects.js?v=5d";
import { openInterrogationForSuspect, renderInterrogationView } from "./interrogation.js?v=5d";
import { renderNotebookView } from "./notebook.js?v=5d";
import { renderBoardView } from "./board.js?v=5d";
import { clearSavedPositions } from "./board-layout.js?v=5d";
import { renderAccusationView } from "./accusation.js?v=5d";
import { loadAndShowResolution, renderResolutionView } from "./resolution.js?v=5d";
import {
  confirmAndEnterDsaLab,
  enterDsaLabSafely,
  exitDsaLabToPlayer,
  renderDsaLabView,
} from "./dsa-lab.js?v=5d";
import { openCollectedEvidenceModal } from "./evidence.js?v=5d";
import {
  escapeHtml,
  getEvidenceMeta,
  getLocationAsset,
  getSuspectPortrait,
  stripOuterQuotes,
} from "./utils.js?v=5d";

let briefingTimers = [];
let pendingConfirmAction = null;

function clearBriefingTimers() {
  briefingTimers.forEach((id) => clearTimeout(id));
  briefingTimers = [];
}

function applySettingsToDom() {
  document.body.classList.toggle("reduced-motion", appState.settings.reducedMotion);
  const soundOn = appState.settings.soundEnabled;

  document.querySelectorAll("[data-sound-toggle]").forEach((btn) => {
    const label = btn.querySelector("[data-sound-label]");
    if (label) {
      label.textContent = soundOn ? "Sound: On" : "Sound: Muted";
    }
    btn.setAttribute("aria-pressed", soundOn ? "true" : "false");
  });

  const settingSoundBtn = document.getElementById("setting-sound-btn");
  if (settingSoundBtn) {
    settingSoundBtn.textContent = soundOn ? "Enabled" : "Muted";
  }

  const settingMotionBtn = document.getElementById("setting-motion-btn");
  if (settingMotionBtn) {
    settingMotionBtn.textContent = appState.settings.reducedMotion ? "Reduced" : "Standard";
  }
}

function updateBackendBanner() {
  const banner = document.getElementById("backend-status-banner");
  const msgEl = document.getElementById("backend-status-msg");
  if (!banner || !msgEl) {
    return;
  }
  if (!appState.backendOnline && appState.backendError) {
    msgEl.textContent = appState.backendError;
    banner.classList.add("is-visible");
  } else {
    banner.classList.remove("is-visible");
  }
}

async function loadSessionData() {
  try {
    const [
      cases,
      state,
      locations,
      suspects,
      collected,
      contradictions,
      connections,
      hypotheses,
      graph,
    ] = await Promise.all([
      api.getCases(),
      api.getState(),
      api.getLocations(),
      api.getSuspects(),
      api.getCollectedEvidence(),
      api.getContradictions(),
      api.getConnections(),
      api.getHypotheses(),
      api.getGraph(),
    ]);

    appState.backendOnline = true;
    appState.backendError = null;
    appState.cases = cases || [];
    appState.gameState = state;
    appState.locations = locations || [];
    appState.suspects = suspects || [];
    appState.collectedEvidence = collected || [];
    appState.contradictionsData = contradictions || {
      confirmed_count: 0,
      total_count: 4,
      confirmed: [],
      recorded_statements: [],
    };
    appState.connectionsData = connections || { validated_links: [], explained_misleading: [] };
    appState.hypotheses = hypotheses || [];
    appState.graphData = graph || { visible_vertex_count: 0, edge_count: 0, nodes: [], edges: [] };

    if (state?.solved) {
      try {
        appState.resolutionData = await api.getResolution();
      } catch (_) {}
    } else {
      appState.resolutionData = null;
    }
  } catch (err) {
    appState.backendOnline = false;
    appState.backendError = err.message || "Backend unavailable.";
  }

  updateBackendBanner();
  renderAllScreens();
}

function renderLanding() {
  const continueBtn = document.getElementById("btn-landing-continue");
  const sessionPill = document.getElementById("landing-session-pill");
  const sessionText = document.getElementById("landing-session-text");

  const activeProg = hasActiveProgress();
  if (continueBtn) {
    continueBtn.hidden = !activeProg;
  }
  if (sessionPill && sessionText) {
    if (!appState.backendOnline) {
      sessionPill.hidden = false;
      sessionText.textContent = "Server offline — start mysterymesh_server.exe to connect.";
    } else if (activeProg && appState.gameState) {
      const c = appState.gameState.counts;
      const statusSuffix = appState.gameState.solved
        ? "Case Solved"
        : `${c.evidence_discovered}/${c.playable_evidence_total} Evidence, ${c.connections} Links`;
      sessionPill.hidden = false;
      sessionText.innerHTML =
        `Active Session: <strong>${escapeHtml(appState.gameState.title)}</strong> ` +
        `(${escapeHtml(statusSuffix)})`;
    } else {
      sessionPill.hidden = true;
    }
  }
}

function renderArchive() {
  const container = document.getElementById("archive-cases-container");
  if (!container) {
    return;
  }

  if (!appState.backendOnline) {
    container.innerHTML = `
      <div class="shell-panel">
        <h2 class="shell-panel-title">Archive Unavailable</h2>
        <p class="setting-desc">Cannot load case dossiers while the local C backend is unreachable. Start <code>mysterymesh_server.exe</code> and retry.</p>
      </div>`;
    return;
  }

  if (!appState.cases.length) {
    container.innerHTML = `
      <div class="shell-panel">
        <h2 class="shell-panel-title">No Case Dossiers Found</h2>
        <p class="setting-desc">No playable JSON cases were reported by the backend.</p>
      </div>`;
    return;
  }

  const activeCaseId = appState.gameState?.case_id;
  const activeProg = hasActiveProgress();

  container.innerHTML = appState.cases
    .map((c, idx) => {
      const isCurrent = activeCaseId === c.id;
      const counts = isCurrent && appState.gameState ? appState.gameState.counts : null;
      const evLabel = counts ? `${counts.evidence_discovered} / ${counts.playable_evidence_total}` : `0 / ${c.playable_evidence_count}`;
      const connLabel = counts ? `${counts.connections}` : "0";
      const intLabel = counts ? `${counts.suspects_interviewed} / ${counts.total_suspects}` : `0 / ${c.suspect_count}`;
      const statusLabel = isCurrent && appState.gameState?.solved
        ? "Solved"
        : (isCurrent && activeProg ? "In Progress" : "Unopened");

      const caseNumber = `CASE ${String(idx + 1).padStart(2, "0")}`;

      return `
        <article class="case-folder">
          <div class="case-folder-tab">${escapeHtml(caseNumber)}</div>
          <div class="case-cover-wrap">
            <img class="case-cover-img" src="assets/images/case01-chime-cover.jpg" alt="Atmospheric illustration for ${escapeHtml(c.title)}" />
            <div class="case-cover-frame"></div>
            <svg class="case-seal-badge" aria-hidden="true"><use href="#icon-wax-seal"></use></svg>
          </div>
          <div class="case-folder-body">
            <div>
              <div class="case-meta-row">
                <span class="meta-stamp">${escapeHtml(c.difficulty || "Intermediate")}</span>
                <span class="meta-stamp">${escapeHtml(c.estimated_duration || "8-12 min")}</span>
                <span class="meta-stamp ${statusLabel === "In Progress" ? "meta-stamp--wine" : statusLabel === "Solved" ? "meta-stamp--emerald" : ""}">${escapeHtml(statusLabel)}</span>
              </div>
              <h2 class="case-folder-title">${escapeHtml(c.title)}</h2>
              <p class="case-folder-desc">${escapeHtml(c.briefing)}</p>
            </div>

            <div class="case-progress-strip">
              <div>
                <div class="progress-metric-label">Evidence</div>
                <div class="progress-metric-val">${escapeHtml(evLabel)}</div>
              </div>
              <div>
                <div class="progress-metric-label">Connections</div>
                <div class="progress-metric-val">${escapeHtml(connLabel)}</div>
              </div>
              <div>
                <div class="progress-metric-label">Interviewed</div>
                <div class="progress-metric-val">${escapeHtml(intLabel)}</div>
              </div>
              <div>
                <div class="progress-metric-label">Locations</div>
                <div class="progress-metric-val">${escapeHtml(String(c.location_count))}</div>
              </div>
            </div>

            <div class="case-folder-actions">
              <div class="case-action-buttons">
                ${
                  isCurrent && activeProg
                    ? `<button class="btn btn-primary" data-action="continue-case">${appState.gameState?.solved ? "View Case Resolution" : "Continue Investigation"}</button>
                       <button class="btn btn-secondary" data-action="restart-case" data-case-id="${escapeHtml(c.id)}">Start Fresh (Reset)</button>`
                    : `<button class="btn btn-primary" data-action="start-case" data-case-id="${escapeHtml(c.id)}">Open Dossier &amp; Begin</button>`
                }
              </div>
              <span class="session-note">Session state persists for the running local server session.</span>
            </div>
          </div>
        </article>`;
    })
    .join("");
}

function renderBriefing(instant = false) {
  const gs = appState.gameState;
  if (!gs) {
    return;
  }

  document.getElementById("briefing-case-id").textContent = "CONFIDENTIAL DOSSIER";
  document.getElementById("briefing-title").textContent = gs.title;
  document.getElementById("briefing-incident").textContent = gs.briefing;

  const locList = document.getElementById("briefing-locations-list");
  locList.innerHTML = appState.locations
    .map((l) => `<li><strong>${escapeHtml(l.name)}:</strong> ${escapeHtml(l.description)}</li>`)
    .join("");

  const rulesList = document.getElementById("briefing-rules-list");
  const ruleLines = (gs.rules_text || "")
    .split("\n")
    .map((s) => s.trim())
    .filter((s) => s && !s.toLowerCase().startsWith("case rules"));
  rulesList.innerHTML = ruleLines
    .map((line) => `<li>${escapeHtml(line.replace(/^\d+\.\s*/, ""))}</li>`)
    .join("");

  const glossaryGrid = document.getElementById("briefing-glossary-grid");
  const glossaryLines = (gs.glossary_text || "")
    .split("\n")
    .map((s) => s.trim())
    .filter((s) => s && !s.toLowerCase().startsWith("glossary"));
  glossaryGrid.innerHTML = glossaryLines
    .map((line) => {
      const cleaned = line.replace(/^-\s*/, "");
      const parts = cleaned.split(":");
      if (parts.length > 1) {
        return `<div class="glossary-item"><strong>${escapeHtml(parts[0])}:</strong> ${escapeHtml(parts.slice(1).join(":"))}</div>`;
      }
      return `<div class="glossary-item">${escapeHtml(cleaned)}</div>`;
    })
    .join("");

  const suspectGrid = document.getElementById("briefing-suspects-grid");
  suspectGrid.innerHTML = appState.suspects
    .map(
      (s) => `
      <div class="suspect-preview-card">
        <div class="suspect-preview-head">
          <span class="suspect-preview-name">${escapeHtml(s.name)}</span>
          <span class="suspect-preview-role">${escapeHtml(s.role)}</span>
        </div>
        <p class="suspect-preview-bg">${escapeHtml(s.background || "")}</p>
        <p class="suspect-preview-quote">&ldquo;${escapeHtml(stripOuterQuotes(s.statement))}&rdquo;</p>
      </div>`
    )
    .join("");

  runBriefingReveal(instant || appState.settings.reducedMotion);
}

function revealAllBriefingSections() {
  clearBriefingTimers();
  document.querySelectorAll("#screen-briefing .briefing-section").forEach((sec) => {
    sec.classList.remove("is-pending");
  });
  document.querySelectorAll("#chime-ticks .chime-tick").forEach((t) => {
    t.classList.add("is-struck");
  });
  const skipBtn = document.getElementById("btn-skip-briefing");
  if (skipBtn) {
    skipBtn.hidden = true;
  }
}

function runBriefingReveal(immediate) {
  clearBriefingTimers();
  const sections = Array.from(document.querySelectorAll("#screen-briefing .briefing-section"));
  const ticks = Array.from(document.querySelectorAll("#chime-ticks .chime-tick"));
  const skipBtn = document.getElementById("btn-skip-briefing");

  if (immediate) {
    revealAllBriefingSections();
    return;
  }

  sections.forEach((sec, idx) => {
    sec.classList.toggle("is-pending", idx > 0);
  });
  ticks.forEach((t) => t.classList.remove("is-struck"));
  if (skipBtn) {
    skipBtn.hidden = false;
  }

  ticks.forEach((tick, i) => {
    const id = setTimeout(() => {
      tick.classList.add("is-struck");
      if (i === 0) {
        playRegularChime();
      } else if (i === 12) {
        playThirteenthChime();
      }
    }, i * 180);
    briefingTimers.push(id);
  });

  sections.forEach((sec, idx) => {
    if (idx === 0) {
      return;
    }
    const id = setTimeout(() => {
      sec.classList.remove("is-pending");
      if (idx === sections.length - 1 && skipBtn) {
        skipBtn.hidden = true;
      }
    }, idx * 580);
    briefingTimers.push(id);
  });
}

function renderOverviewView() {
  const container = document.getElementById("view-overview-root");
  const gs = appState.gameState;
  if (!container || !gs) {
    return;
  }

  const c = gs.counts || {};
  const archiveLoc = (appState.locations || []).find((l) => l.id === "L02");
  const drawerDone = (archiveLoc?.actions || []).some((a) => a.id === "ACT_ARCHIVE_DRAWER" && a.completed);
  const validatedCount = (appState.connectionsData?.validated_links || []).length;

  const locationCardsHtml = (appState.locations || [])
    .map((loc) => {
      const asset = getLocationAsset(loc.id);
      const collected = (loc.evidence || []).filter((e) => e.collected).length;
      const accessible = (loc.evidence || []).length;
      const hasPendingAction = (loc.actions || []).some((a) => !a.completed);
      return `
        <article class="ws-loc-card">
          <div class="ws-loc-thumb-wrap">
            <img class="ws-loc-thumb" src="${escapeHtml(asset.image)}" alt="${escapeHtml(loc.name)}" />
            <span class="ws-loc-progress">${collected} / ${accessible} Collected</span>
          </div>
          <div class="ws-loc-body">
            <h3 class="ws-card-title">${escapeHtml(loc.name)}</h3>
            <p class="ws-card-desc">${escapeHtml(loc.description)}</p>
            <div class="ws-card-foot">
              <span class="ws-card-hint">${hasPendingAction ? "Searchable fixture available" : "Ready to examine"}</span>
              <button type="button" class="btn btn-secondary btn-compact" data-overview-loc="${escapeHtml(loc.id)}">
                Explore Scene
              </button>
            </div>
          </div>
        </article>`;
    })
    .join("");

  const suspectCardsHtml = (appState.suspects || [])
    .map((s) => {
      const portrait = getSuspectPortrait(s.id);
      return `
        <button type="button" class="ws-suspect-card" data-overview-suspect="${escapeHtml(s.id)}">
          <div class="ws-suspect-img-wrap">
            <img class="ws-suspect-img" src="${escapeHtml(portrait)}" alt="${escapeHtml(s.name)}" />
          </div>
          <div class="ws-suspect-meta">
            <div class="ws-suspect-name">${escapeHtml(s.name)}</div>
            <div class="ws-suspect-role">${escapeHtml(s.role)}</div>
            <div class="ws-suspect-badges">
              <span class="meta-stamp ${s.interviewed ? "meta-stamp--emerald" : ""}">
                ${s.interviewed ? "Interviewed" : "Unquestioned"}
              </span>
              ${s.confronted ? `<span class="meta-stamp meta-stamp--wine">Confronted</span>` : ""}
            </div>
          </div>
        </button>`;
    })
    .join("");

  const recentEv = (appState.collectedEvidence || []).slice(-4).reverse();
  const recentHtml = recentEv.length
    ? recentEv
        .map((ev) => {
          const meta = getEvidenceMeta(ev.id);
          return `
            <button type="button" class="ws-recent-item" data-overview-ev="${escapeHtml(ev.id)}">
              <span class="ev-id-pill">${escapeHtml(ev.id)}</span>
              <div class="ws-recent-text">
                <div class="ws-recent-title">${escapeHtml(ev.title)}</div>
                <div class="ws-recent-sub">${escapeHtml(ev.location_name)} &middot; ${escapeHtml(meta.category)}</div>
              </div>
            </button>`;
        })
        .join("")
    : `<p class="setting-desc" style="margin:0;">No evidence inspected yet. Enter one of the three academy scenes above to examine physical clues and ledgers.</p>`;

  const objectives = [
    {
      required: true,
      done: (c.evidence_discovered || 0) >= 6,
      text: `Gather core physical & log evidence (${c.evidence_discovered || 0}/${c.playable_evidence_total || 9} collected)`,
    },
    {
      required: true,
      done: validatedCount >= 3,
      text: `Establish validated proof links on Evidence Board (${validatedCount} active)`,
    },
    {
      required: true,
      done: Boolean(gs.solved),
      text: "Submit & confirm Final Accusation report",
    },
    {
      required: false,
      done: drawerDone,
      text: "Search locked secondary drawer inside Archive",
    },
    {
      required: false,
      done: (c.suspects_interviewed || 0) >= (c.total_suspects || 4),
      text: `Interview all four suspects (${c.suspects_interviewed || 0}/${c.total_suspects || 4})`,
    },
    {
      required: false,
      done: (c.contradictions_identified || 0) >= (c.total_contradictions || 4),
      text: `Expose contradictions (${c.contradictions_identified || 0}/${c.total_contradictions || 4})`,
    },
  ];

  container.innerHTML = `
    <div class="shell-heading-row">
      <div>
        <div class="shell-kicker">Detective Workspace &middot; ${gs.solved ? "Case Solved" : "Midnight Inquiry"}</div>
        <h1 class="shell-title">${escapeHtml(gs.title)}</h1>
      </div>
      <div class="ws-top-actions">
        <button type="button" class="btn btn-secondary" data-nav-screen="briefing">Review Dossier</button>
        <button type="button" class="btn btn-secondary" id="btn-ws-open-board">Evidence Board</button>
        <button type="button" class="btn btn-primary" id="btn-ws-open-accuse">
          ${gs.solved ? "Case Resolution" : "Final Accusation"}
        </button>
      </div>
    </div>

    <div class="ws-progress-strip" aria-label="Investigation progress summary">
      <div class="ws-prog-item">
        <span class="ws-prog-label">Collected Evidence</span>
        <span class="ws-prog-val">${c.evidence_discovered || 0} / ${c.playable_evidence_total || 9}</span>
      </div>
      <div class="ws-prog-item">
        <span class="ws-prog-label">Suspects Interviewed</span>
        <span class="ws-prog-val">${c.suspects_interviewed || 0} / ${c.total_suspects || 4}</span>
      </div>
      <div class="ws-prog-item">
        <span class="ws-prog-label">Contradictions Found</span>
        <span class="ws-prog-val">${c.contradictions_identified || 0} / ${c.total_contradictions || 4}</span>
      </div>
      <div class="ws-prog-item">
        <span class="ws-prog-label">Validated Links</span>
        <span class="ws-prog-val">${c.connections || 0}</span>
      </div>
    </div>

    <section class="ws-section">
      <div class="ws-section-head">
        <h2 class="ws-section-title">Investigation Scenes</h2>
        <button type="button" class="btn-link-muted" id="btn-ws-all-locations">Open Location Explorer &rarr;</button>
      </div>
      <div class="ws-loc-grid">${locationCardsHtml}</div>
    </section>

    <section class="ws-section">
      <div class="ws-section-head">
        <h2 class="ws-section-title">Persons of Interest</h2>
        <button type="button" class="btn-link-muted" id="btn-ws-all-suspects">View Full Dossiers &rarr;</button>
      </div>
      <div class="ws-suspect-grid">${suspectCardsHtml}</div>
    </section>

    <div class="ws-desk-two-col">
      <section class="shell-panel">
        <div class="ws-section-head" style="margin-bottom:12px;">
          <h2 class="shell-panel-title" style="margin:0;">Recent Evidence Collected</h2>
          <button type="button" class="btn-link-muted" id="btn-ws-nb-shortcut">Open Notebook &rarr;</button>
        </div>
        <div class="ws-recent-list">${recentHtml}</div>
      </section>

      <section class="shell-panel">
        <h2 class="shell-panel-title">Investigation Objectives</h2>
        <ul class="ws-objectives-list">
          ${objectives
            .map(
              (obj) => `
              <li class="ws-obj-item ${obj.done ? "is-done" : ""}">
                <span class="ws-obj-dot">${obj.done ? "&#10003;" : ""}</span>
                <span>
                  <strong style="font-size:0.74rem;text-transform:uppercase;letter-spacing:0.06em;color:var(--gold);margin-right:6px;">
                    ${obj.required ? "[Required]" : "[Optional]"}
                  </strong>
                  ${escapeHtml(obj.text)}
                </span>
              </li>`
            )
            .join("")}
        </ul>
      </section>
    </div>`;

  container.querySelectorAll("[data-nav-screen]").forEach((btn) => {
    btn.addEventListener("click", () => {
      showScreen(btn.dataset.navScreen);
      if (btn.dataset.navScreen === "briefing") {
        renderBriefing(true);
      }
    });
  });

  document.getElementById("btn-ws-open-board")?.addEventListener("click", () => showShellView("board"));
  document.getElementById("btn-ws-open-accuse")?.addEventListener("click", () => {
    if (gs.solved) {
      loadAndShowResolution(false);
    } else {
      showShellView("accusation");
    }
  });
  document.getElementById("btn-ws-nb-shortcut")?.addEventListener("click", () => showShellView("notebook"));
  document.getElementById("btn-ws-all-locations")?.addEventListener("click", () => showShellView("locations"));
  document.getElementById("btn-ws-all-suspects")?.addEventListener("click", () => showShellView("suspects"));

  container.querySelectorAll("[data-overview-loc]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.selectedLocationId = btn.dataset.overviewLoc;
      showShellView("locations", true, btn.dataset.overviewLoc);
      renderLocationsView(loadSessionData);
    });
  });

  container.querySelectorAll("[data-overview-suspect]").forEach((btn) => {
    btn.addEventListener("click", () => {
      openInterrogationForSuspect(btn.dataset.overviewSuspect, loadSessionData);
    });
  });

  container.querySelectorAll("[data-overview-ev]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const ev = (appState.collectedEvidence || []).find((e) => e.id === btn.dataset.overviewEv);
      if (ev) {
        openCollectedEvidenceModal(ev);
      }
    });
  });
}

function handleReplayWithConfirm() {
  const caseId = appState.gameState?.case_id || "CASE01";
  askConfirmation(
    "Replay Investigation?",
    "Starting fresh will reset all discovered evidence, board links, hypotheses, interrogations, and your solved verdict.",
    () => handleStartFreshCase(caseId)
  );
}

function renderShell() {
  const gs = appState.gameState;
  if (!gs) {
    return;
  }

  document.getElementById("shell-mode-label").textContent =
    gs.mode === "dsa_lab" ? "DSA Lab Mode" : "Player Mode";

  const whatifBtn = document.getElementById("btn-topbar-whatif");
  if (whatifBtn) {
    whatifBtn.hidden = !gs.whatif_active;
  }

  const accLabel = document.getElementById("nav-label-accusation");
  if (accLabel) {
    accLabel.textContent = gs.solved ? "Case Resolution" : "Final Accusation";
  }

  renderOverviewView();
  renderLocationsView(loadSessionData);
  renderSuspectsView(loadSessionData);
  renderInterrogationView(loadSessionData);
  renderNotebookView(loadSessionData);

  if (appState.activeShellView === "board") {
    renderBoardView(loadSessionData);
  }
  if (appState.activeShellView === "accusation") {
    renderAccusationView(loadSessionData, () => loadAndShowResolution(true));
  }
  if (appState.activeShellView === "resolution") {
    renderResolutionView({
      onReplayConfirm: handleReplayWithConfirm,
      onRefreshData: loadSessionData,
    });
  }
  if (appState.activeShellView === "dsa") {
    renderDsaLabView(loadSessionData);
  }
}

function renderAllScreens() {
  applySettingsToDom();
  renderLanding();
  renderArchive();
  if (appState.activeScreen === "briefing") {
    renderBriefing(false);
  } else {
    renderBriefing(true);
  }
  renderShell();
}

function askConfirmation(title, message, onConfirm) {
  document.getElementById("confirm-modal-title").textContent = title;
  document.getElementById("confirm-modal-msg").textContent = message;
  pendingConfirmAction = onConfirm;
  openModal("modal-confirm");
}

async function handleStartFreshCase(caseId) {
  try {
    await api.startCase(caseId);
    clearSavedPositions(caseId || appState.gameState?.case_id || "CASE01");
    resetTransientUiState();
    await loadSessionData();
    showScreen("briefing");
    renderBriefing(false);
  } catch (err) {
    appState.backendOnline = false;
    appState.backendError = err.message;
    updateBackendBanner();
  }
}

function createDustParticles() {
  const container = document.getElementById("dust-container");
  if (!container) {
    return;
  }
  const positions = [
    [12, 78, 0, 13], [22, 62, 2.4, 15], [34, 84, 5.1, 12],
    [48, 70, 1.2, 16], [64, 82, 4.0, 14], [76, 65, 6.5, 13],
    [88, 75, 3.2, 15], [18, 42, 7.0, 17], [56, 48, 2.8, 14],
  ];
  container.innerHTML = positions
    .map(
      ([left, top, delay, dur]) =>
        `<span class="dust-particle" style="left:${left}%;top:${top}%;animation-delay:${delay}s;animation-duration:${dur}s;"></span>`
    )
    .join("");
}

function syncFromHashRoute() {
  const route = parseRouteFromHash();
  if (route.screen === "shell") {
    showShellView(route.shellView, false, route.param);
    renderShell();
    if (route.shellView === "interrogation" && (!appState.currentDialogueNode || appState.currentDialogueNode.suspect_id !== appState.selectedSuspectId)) {
      openInterrogationForSuspect(appState.selectedSuspectId, loadSessionData);
    }
  } else {
    showScreen(route.screen, false);
    if (route.screen === "briefing") {
      renderBriefing(true);
    }
  }
}

function bindEvents() {
  document.getElementById("btn-landing-begin").addEventListener("click", () => {
    playRegularChime();
    showScreen("archive");
  });

  document.getElementById("btn-landing-continue").addEventListener("click", () => {
    playRegularChime();
    if (appState.gameState?.solved) {
      loadAndShowResolution(false);
    } else {
      showShellView("overview");
      renderShell();
    }
  });

  document.getElementById("btn-open-howto").addEventListener("click", () => openModal("modal-howto"));
  document.getElementById("btn-open-settings").addEventListener("click", () => openModal("modal-settings"));
  document.getElementById("btn-retry-backend").addEventListener("click", () => loadSessionData());

  document.querySelectorAll("[data-sound-toggle]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const enabled = toggleSound();
      applySettingsToDom();
      if (enabled) {
        playRegularChime();
      }
    });
  });

  document.getElementById("setting-sound-btn").addEventListener("click", () => {
    toggleSound();
    applySettingsToDom();
  });

  document.getElementById("setting-motion-btn").addEventListener("click", () => {
    appState.settings.reducedMotion = !appState.settings.reducedMotion;
    saveSettings();
    applySettingsToDom();
  });

  document.querySelectorAll("[data-close-modal]").forEach((btn) => {
    btn.addEventListener("click", () => closeModal(btn.dataset.closeModal));
  });
  document.querySelectorAll(".modal-backdrop").forEach((backdrop) => {
    backdrop.addEventListener("click", (ev) => {
      if (ev.target === backdrop) {
        closeModal(backdrop.id);
      }
    });
  });

  document.getElementById("btn-confirm-proceed").addEventListener("click", async () => {
    closeModal("modal-confirm");
    if (pendingConfirmAction) {
      const fn = pendingConfirmAction;
      pendingConfirmAction = null;
      await fn();
    }
  });

  document.getElementById("archive-cases-container").addEventListener("click", async (ev) => {
    const btn = ev.target.closest("button[data-action]");
    if (!btn) {
      return;
    }
    const action = btn.dataset.action;
    const caseId = btn.dataset.caseId;

    if (action === "continue-case") {
      if (appState.gameState?.solved) {
        await loadAndShowResolution(false);
      } else {
        showShellView("overview");
        renderShell();
      }
    } else if (action === "start-case") {
      await handleStartFreshCase(caseId);
    } else if (action === "restart-case") {
      askConfirmation(
        "Restart Investigation?",
        "Starting fresh will clear your currently discovered evidence, connections, interrogations, and hypotheses for this session.",
        () => handleStartFreshCase(caseId)
      );
    }
  });

  document.getElementById("btn-skip-briefing").addEventListener("click", () => {
    revealAllBriefingSections();
  });

  document.getElementById("btn-enter-investigation").addEventListener("click", () => {
    playRegularChime();
    showShellView("overview");
    renderShell();
  });

  document.querySelectorAll("[data-nav-screen]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const target = btn.dataset.navScreen;
      showScreen(target);
      if (target === "briefing") {
        renderBriefing(true);
      }
    });
  });

  document.getElementById("btn-dsa-warning-proceed")?.addEventListener("click", async () => {
    await confirmAndEnterDsaLab(loadSessionData);
  });

  document.getElementById("btn-topbar-whatif")?.addEventListener("click", async () => {
    await enterDsaLabSafely("whatif", loadSessionData);
  });

  document.querySelectorAll(".shell-nav-item[data-shell-view]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const targetView = btn.dataset.shellView;
      if (targetView === "dsa") {
        await enterDsaLabSafely(appState.dsaActiveModule || "graph", loadSessionData);
        return;
      }
      if (appState.activeShellView === "dsa" && appState.gameState?.mode === "dsa_lab" && !appState.gameState?.whatif_active) {
        /* Cleanly restore Player Mode protection when returning to normal player screens */
        try {
          await api.setMode("player");
          await loadSessionData();
        } catch (_) {}
      }
      showShellView(targetView);
      renderShell();
    });
  });

  window.addEventListener("mm:view-updated", () => renderShell());
  window.addEventListener("hashchange", syncFromHashRoute);
}

async function init() {
  createDustParticles();
  applySettingsToDom();
  bindEvents();

  const route = parseRouteFromHash();
  await loadSessionData();

  if (route.screen === "shell") {
    showShellView(route.shellView, false, route.param);
    renderShell();
    if (route.shellView === "interrogation") {
      await openInterrogationForSuspect(appState.selectedSuspectId, loadSessionData);
    }
  } else {
    showScreen(route.screen, false);
    if (route.screen === "briefing") {
      renderBriefing(false);
    }
  }
}

init();
