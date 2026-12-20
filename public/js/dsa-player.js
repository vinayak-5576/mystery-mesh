/* Shared Animation Player, Pseudocode Highlighter & Complexity Card Helper for DSA Lab. */
import { appState } from "./state.js?v=5d";
import { escapeHtml } from "./utils.js?v=5d";

let activeTimer = null;
let keyHandlerAttached = false;
let currentHooks = null;

export function stopAnimationTimer() {
  if (activeTimer) {
    clearInterval(activeTimer);
    activeTimer = null;
  }
}

export function createAnimState(totalSteps) {
  return {
    stepIndex: totalSteps > 0 ? 0 : -1,
    totalSteps,
    playing: false,
    speed: 1,
  };
}

export function attachPresentationKeyShortcuts(hooks) {
  currentHooks = hooks;
  if (keyHandlerAttached) {
    return;
  }
  keyHandlerAttached = true;
  window.addEventListener("keydown", (ev) => {
    if (appState.activeScreen !== "shell" || appState.activeShellView !== "dsa") {
      return;
    }
    if (ev.target && ["INPUT", "TEXTAREA", "SELECT"].includes(ev.target.tagName)) {
      return;
    }
    if (!currentHooks) {
      return;
    }
    if (ev.code === "Space" && currentHooks.togglePlay) {
      ev.preventDefault();
      currentHooks.togglePlay();
    } else if (ev.code === "ArrowRight" && currentHooks.next) {
      ev.preventDefault();
      currentHooks.next();
    } else if (ev.code === "ArrowLeft" && currentHooks.prev) {
      ev.preventDefault();
      currentHooks.prev();
    } else if (ev.code === "Home" && currentHooks.restart) {
      ev.preventDefault();
      currentHooks.restart();
    } else if (ev.code === "End" && currentHooks.final) {
      ev.preventDefault();
      currentHooks.final();
    } else if ((ev.key === "f" || ev.key === "F") && currentHooks.togglePresentation) {
      ev.preventDefault();
      currentHooks.togglePresentation();
    } else if (ev.code === "Escape" && appState.dsaPresentationMode && currentHooks.exitPresentation) {
      ev.preventDefault();
      currentHooks.exitPresentation();
    }
  });
}

export function buildControlsBarHtml(prefix, anim, currentExplanation) {
  const stepDisplay =
    anim.totalSteps > 0 ? `Step ${anim.stepIndex + 1} / ${anim.totalSteps}` : "No steps";
  const speeds = [0.5, 1, 2, 4];

  return `
    <div class="dsa-player-wrap">
      <div class="dsa-player-bar" role="toolbar" aria-label="Algorithm animation controls">
        <div class="dsa-player-btns">
          <button type="button" class="btn btn-primary btn-compact" id="${escapeHtml(prefix)}-play" ${anim.totalSteps <= 1 ? "disabled" : ""}>
            ${anim.playing ? "Pause" : "Play"}
          </button>
          <button type="button" class="btn btn-secondary btn-compact" id="${escapeHtml(prefix)}-prev" ${anim.stepIndex <= 0 ? "disabled" : ""}>
            &larr; Prev
          </button>
          <button type="button" class="btn btn-secondary btn-compact" id="${escapeHtml(prefix)}-next" ${anim.stepIndex >= anim.totalSteps - 1 ? "disabled" : ""}>
            Next &rarr;
          </button>
          <button type="button" class="btn btn-ghost btn-compact" id="${escapeHtml(prefix)}-restart" ${anim.totalSteps === 0 ? "disabled" : ""}>
            Restart
          </button>
          <button type="button" class="btn btn-ghost btn-compact" id="${escapeHtml(prefix)}-final" ${anim.totalSteps === 0 ? "disabled" : ""}>
            Final
          </button>
        </div>

        <div class="dsa-player-meta">
          <span class="ev-id-pill" id="${escapeHtml(prefix)}-counter">${escapeHtml(stepDisplay)}</span>
          <div class="dsa-speed-group" aria-label="Playback speed">
            ${speeds
              .map(
                (sp) => `
                <button type="button"
                        class="dsa-speed-btn ${anim.speed === sp ? "is-active" : ""}"
                        data-player-speed="${sp}">
                  ${sp}x
                </button>`
              )
              .join("")}
          </div>
        </div>
      </div>

      <div class="dsa-op-banner" id="${escapeHtml(prefix)}-op-explain">
        <span class="dsa-op-kicker">Current Operation</span>
        <div class="dsa-op-text">${escapeHtml(currentExplanation || "Select parameters and step through execution.")}</div>
      </div>
    </div>`;
}

export function bindControlsBar(prefix, anim, onUpdate, extraHooks = {}) {
  const stepIntervalMs = () => Math.max(180, Math.round(900 / (anim.speed || 1)));

  const doPause = () => {
    anim.playing = false;
    stopAnimationTimer();
  };

  const doNext = () => {
    if (anim.stepIndex < anim.totalSteps - 1) {
      anim.stepIndex++;
      onUpdate();
    } else {
      doPause();
      onUpdate();
    }
  };

  const doPrev = () => {
    doPause();
    if (anim.stepIndex > 0) {
      anim.stepIndex--;
      onUpdate();
    }
  };

  const doRestart = () => {
    doPause();
    anim.stepIndex = anim.totalSteps > 0 ? 0 : -1;
    onUpdate();
  };

  const doFinal = () => {
    doPause();
    anim.stepIndex = anim.totalSteps - 1;
    onUpdate();
  };

  const togglePlay = () => {
    if (anim.totalSteps <= 1) {
      return;
    }
    if (anim.playing) {
      doPause();
      onUpdate();
      return;
    }
    if (anim.stepIndex >= anim.totalSteps - 1) {
      anim.stepIndex = 0;
    }
    anim.playing = true;
    stopAnimationTimer();
    activeTimer = setInterval(() => {
      if (anim.stepIndex < anim.totalSteps - 1) {
        anim.stepIndex++;
        onUpdate();
      } else {
        doPause();
        onUpdate();
      }
    }, stepIntervalMs());
    onUpdate();
  };

  document.getElementById(`${prefix}-play`)?.addEventListener("click", togglePlay);
  document.getElementById(`${prefix}-prev`)?.addEventListener("click", doPrev);
  document.getElementById(`${prefix}-next`)?.addEventListener("click", doNext);
  document.getElementById(`${prefix}-restart`)?.addEventListener("click", doRestart);
  document.getElementById(`${prefix}-final`)?.addEventListener("click", doFinal);

  document.querySelectorAll("[data-player-speed]").forEach((btn) => {
    btn.addEventListener("click", () => {
      anim.speed = Number(btn.dataset.playerSpeed) || 1;
      if (anim.playing) {
        stopAnimationTimer();
        activeTimer = setInterval(() => {
          if (anim.stepIndex < anim.totalSteps - 1) {
            anim.stepIndex++;
            onUpdate();
          } else {
            doPause();
            onUpdate();
          }
        }, stepIntervalMs());
      }
      onUpdate();
    });
  });

  document.querySelectorAll("[data-jump-step]").forEach((btn) => {
    btn.addEventListener("click", () => {
      doPause();
      anim.stepIndex = Number(btn.dataset.jumpStep);
      onUpdate();
    });
  });

  attachPresentationKeyShortcuts({
    togglePlay,
    next: doNext,
    prev: doPrev,
    restart: doRestart,
    final: doFinal,
    ...extraHooks,
  });
}

export function buildExecutionHistoryHtml(lines, activeIndex) {
  if (!lines || !lines.length) {
    return `<p class="setting-desc" style="margin:0;">Run the algorithm to inspect recorded backend steps.</p>`;
  }
  return `
    <div class="dsa-exec-history">
      ${lines
        .map(
          (line, idx) => `
          <button type="button"
                  class="dsa-history-row ${idx === activeIndex ? "is-current" : idx < activeIndex ? "is-past" : ""}"
                  data-jump-step="${idx}">
            <span class="dsa-hist-num">${idx + 1}.</span>
            <span>${escapeHtml(line)}</span>
          </button>`
        )
        .join("")}
    </div>`;
}

export function buildAcademicPanelHtml({
  title,
  cFunction,
  coreTime,
  coreSpace,
  traceOverhead,
  inputSummary,
  opCountLabel,
  pseudocode,
  activeLine = -1,
}) {
  return `
    <aside class="dsa-academic-card">
      <div class="dsa-acad-head">
        <span class="meta-stamp">${escapeHtml(cFunction)}</span>
        <h3 class="dsa-acad-title">${escapeHtml(title)}</h3>
      </div>

      <div class="dsa-complexity-grid">
        <div class="dsa-comp-box">
          <span class="dsa-comp-label">Core Time Complexity</span>
          <strong>${escapeHtml(coreTime)}</strong>
        </div>
        <div class="dsa-comp-box">
          <span class="dsa-comp-label">Auxiliary Space</span>
          <strong>${escapeHtml(coreSpace)}</strong>
        </div>
        <div class="dsa-comp-box">
          <span class="dsa-comp-label">Trace Recording Overhead</span>
          <span>${escapeHtml(traceOverhead)}</span>
        </div>
        <div class="dsa-comp-box">
          <span class="dsa-comp-label">Measured Input &amp; Ops</span>
          <span>${escapeHtml(inputSummary)}${opCountLabel ? ` &middot; ${escapeHtml(opCountLabel)}` : ""}</span>
        </div>
      </div>

      <div class="dsa-code-box">
        <div class="dsa-comp-label" style="margin-bottom:6px;">C Algorithm Outline</div>
        <pre class="dsa-pseudocode">${(pseudocode || [])
          .map(
            (ln, idx) =>
              `<span class="dsa-code-line ${idx === activeLine ? "is-active-line" : ""}">${escapeHtml(ln)}</span>`
          )
          .join("\n")}</pre>
      </div>
    </aside>`;
}
