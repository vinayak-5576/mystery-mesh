/* Ceremonial Case Resolution, Epilogue Letter Unsealing & Performance Report View. */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { playRegularChime, playThirteenthChime } from "./audio.js?v=5d";
import { showScreen, showShellView } from "./navigation.js?v=5d";
import { buildPerformanceReportHtml } from "./statistics.js?v=5d";
import { enterOrResumeWhatIf } from "./whatif.js?v=5d";
import { enterDsaLabSafely } from "./dsa-lab.js?v=5d";
import { escapeHtml, getSuspectPortrait, stripOuterQuotes } from "./utils.js?v=5d";

let resolutionTimers = [];

function clearResolutionTimers() {
  resolutionTimers.forEach((id) => clearTimeout(id));
  resolutionTimers = [];
}

export async function loadAndShowResolution(animate = false) {
  try {
    const data = await api.getResolution();
    appState.resolutionData = data;
    appState.resolutionAnimatePending = Boolean(animate);
    showShellView("resolution");
  } catch (err) {
    /* Stay safely where we are if case isn't solved */
  }
}

export function renderResolutionView({ onReplayConfirm, onRefreshData } = {}) {
  const container = document.getElementById("view-resolution-root");
  if (!container) {
    return;
  }

  if (!appState.gameState?.solved) {
    container.innerHTML = `<div class="shell-panel"><p class="setting-desc">Resolution remains sealed until the investigation is solved.</p></div>`;
    return;
  }

  const res = appState.resolutionData;
  if (!res) {
    container.innerHTML = `<div class="shell-panel"><p class="setting-desc">Unsealing official resolution dossier...</p></div>`;
    api.getResolution()
      .then((d) => {
        appState.resolutionData = d;
        renderResolutionView({ onReplayConfirm, onRefreshData });
      })
      .catch(() => {});
    return;
  }

  const suspect = res.suspect || {};
  const method = res.method || {};
  const epilogue = res.epilogue || {};
  const citedLinks = res.cited_links || [];
  const walkthroughLines = String(res.walkthrough || "")
    .split("\n")
    .map((s) => s.trim())
    .filter((s) => s.length > 0 && !s.toLowerCase().startsWith("case resolution walkthrough"));

  const animateNow =
    Boolean(appState.resolutionAnimatePending) &&
    !appState.resolutionRevealed &&
    !appState.settings.reducedMotion;

  container.innerHTML = `
    <div class="res-chamber">
      <div class="res-banner-head res-beat ${animateNow ? "is-hidden-beat" : ""}" data-res-beat="0">
        <div class="res-header-left">
          <svg class="dossier-wax-seal" style="width:58px;height:58px;" aria-hidden="true"><use href="#icon-wax-seal"></use></svg>
          <div>
            <div class="shell-kicker">Inquiry Concluded &middot; Verdict Confirmed</div>
            <h1 class="res-solved-title">CASE SOLVED</h1>
          </div>
        </div>
        <button type="button" class="btn btn-ghost btn-compact" id="btn-res-skip" ${!animateNow ? "hidden" : ""}>
          Skip Sequence
        </button>
      </div>

      <section class="res-verdict-row res-beat ${animateNow ? "is-hidden-beat" : ""}" data-res-beat="1">
        <div class="res-culprit-card">
          <div class="res-portrait-wrap">
            <img src="${escapeHtml(getSuspectPortrait(suspect.id))}" alt="${escapeHtml(suspect.name || "Culprit")}" />
          </div>
          <div>
            <span class="meta-stamp meta-stamp--wine">Confirmed Responsible Party</span>
            <h2 class="res-culprit-name">${escapeHtml(suspect.name || "Confirmed Suspect")}</h2>
            <div class="ev-type-label">${escapeHtml(suspect.id || "")} &middot; ${escapeHtml(suspect.role || "")}</div>
            <div class="res-method-box">
              <strong>Confirmed Method:</strong> ${escapeHtml(method.name || "")}
              <p class="setting-desc" style="margin:4px 0 0;">${escapeHtml(stripOuterQuotes(method.description || ""))}</p>
            </div>
            <div class="res-cited-list">
              <strong>Cited Proof Chain:</strong>
              ${citedLinks
                .map((l) => `<span class="ev-id-pill" title="${escapeHtml(l.consequence)}">[${escapeHtml(l.id)}] ${escapeHtml(l.evidence_a_id)} &harr; ${escapeHtml(l.evidence_b_id)}</span>`)
                .join(" ")}
            </div>
          </div>
        </div>
      </section>

      <section class="res-epilogue-section res-beat ${animateNow ? "is-hidden-beat" : ""}" data-res-beat="2">
        <div class="res-letter-envelope">
          <div class="res-letter-head">
            <div>
              <span class="ev-id-pill">${escapeHtml(epilogue.id || "C10")}</span>
              <span class="ev-type-label" style="margin-left:8px;">Unsealed Epilogue Document</span>
            </div>
            <svg class="res-broken-seal" aria-hidden="true"><use href="#icon-wax-seal"></use></svg>
          </div>
          <h2 class="res-letter-title">${escapeHtml(epilogue.title || "Opened Award Letter")}</h2>
          <p class="res-letter-prose">${escapeHtml(epilogue.text || "")}</p>
        </div>
      </section>

      <section class="res-walkthrough-section res-beat ${animateNow ? "is-hidden-beat" : ""}" data-res-beat="3">
        <h2 class="shell-panel-title">Chronological Reconstruction</h2>
        <div class="res-walkthrough-steps">
          ${walkthroughLines
            .map((line) => `<div class="res-step-line">${escapeHtml(line)}</div>`)
            .join("")}
        </div>
      </section>

      <div class="res-beat ${animateNow ? "is-hidden-beat" : ""}" data-res-beat="4">
        ${buildPerformanceReportHtml(res.statistics)}
      </div>

      <div class="res-actions-bar res-beat ${animateNow ? "is-hidden-beat" : ""}" data-res-beat="5">
        <button type="button" class="btn btn-primary" id="btn-res-whatif">What-if Analysis Sandbox</button>
        <button type="button" class="btn btn-secondary" id="btn-res-board">Review Solved Evidence Board</button>
        <button type="button" class="btn btn-secondary" id="btn-res-notebook">Review Case Notebook</button>
        <button type="button" class="btn btn-wine" id="btn-res-replay">Replay Case</button>
        <button type="button" class="btn btn-ghost" id="btn-res-archive">Return to Archive</button>
      </div>
    </div>`;

  if (animateNow) {
    clearResolutionTimers();
    const beats = Array.from(container.querySelectorAll(".res-beat"));
    beats.forEach((beat, idx) => {
      const id = setTimeout(() => {
        beat.classList.remove("is-hidden-beat");
        if (idx === 0) {
          playThirteenthChime();
        } else if (idx === 2) {
          playRegularChime();
        }
        if (idx === beats.length - 1) {
          appState.resolutionAnimatePending = false;
          appState.resolutionRevealed = true;
          const skip = document.getElementById("btn-res-skip");
          if (skip) {
            skip.hidden = true;
          }
        }
      }, idx * 450);
      resolutionTimers.push(id);
    });
  } else {
    appState.resolutionAnimatePending = false;
    appState.resolutionRevealed = true;
  }

  document.getElementById("btn-res-skip")?.addEventListener("click", () => {
    clearResolutionTimers();
    appState.resolutionAnimatePending = false;
    appState.resolutionRevealed = true;
    container.querySelectorAll(".res-beat").forEach((el) => el.classList.remove("is-hidden-beat"));
    const skip = document.getElementById("btn-res-skip");
    if (skip) {
      skip.hidden = true;
    }
  });

  document.getElementById("btn-res-whatif")?.addEventListener("click", async () => {
    await enterOrResumeWhatIf(onRefreshData);
    await enterDsaLabSafely("whatif", onRefreshData);
  });
  document.getElementById("btn-res-board")?.addEventListener("click", () => showShellView("board"));
  document.getElementById("btn-res-notebook")?.addEventListener("click", () => showShellView("notebook"));
  document.getElementById("btn-res-archive")?.addEventListener("click", () => showScreen("archive"));
  document.getElementById("btn-res-replay")?.addEventListener("click", () => {
    if (onReplayConfirm) {
      onReplayConfirm();
    }
  });
}
