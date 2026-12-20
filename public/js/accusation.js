/* Four-Stage Official Final Accusation Report (authoritative C /api/accuse evaluation). */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { playRegularChime, playThirteenthChime } from "./audio.js?v=5d";
import { showShellView } from "./navigation.js?v=5d";
import { escapeHtml, getSuspectPortrait, stripOuterQuotes } from "./utils.js?v=5d";

const STATUS_LABELS = {
  WRONG_SUSPECT: "Incorrect Suspect",
  WRONG_METHOD: "Incorrect Method",
  INCOMPLETE_PROOF: "Incomplete Proof Chain",
  INSUFFICIENT_PROOF: "Insufficient Supporting Proof",
  CONTRADICTORY: "Contradictory Evidence Cited",
};

function getAvailableProofLinks() {
  const validated = appState.connectionsData?.validated_links || [];
  const misleading = appState.connectionsData?.explained_misleading || [];
  return [...validated, ...misleading];
}

export function renderAccusationView(refreshDataFn, onSolvedTransitionFn) {
  const container = document.getElementById("view-accusation-root");
  if (!container) {
    return;
  }

  if (appState.gameState?.solved) {
    showShellView("resolution");
    return;
  }

  const suspects = appState.suspects || [];
  const methods = appState.gameState?.methods || [];
  const availableLinks = getAvailableProofLinks();
  const stage = appState.accusationStage || 1;

  const selectedSuspect = suspects.find((s) => s.id === appState.accusationSuspectId);
  const selectedMethod = methods.find((m) => m.id === appState.accusationMethodId);
  const citedSet = new Set(appState.accusationCitedLinks || []);

  const stages = [
    { num: 1, title: "Stage 1: Who" },
    { num: 2, title: "Stage 2: How" },
    { num: 3, title: "Stage 3: Proof" },
    { num: 4, title: "Stage 4: Review" },
  ];

  const stepperHtml = `
    <div class="acc-stepper" role="tablist" aria-label="Accusation stages">
      ${stages
        .map(
          (st) => `
          <button type="button"
                  class="acc-step-btn ${stage === st.num ? "is-active" : ""} ${stage > st.num ? "is-completed" : ""}"
                  data-acc-stage="${st.num}">
            ${escapeHtml(st.title)}
          </button>`
        )
        .join("")}
    </div>`;

  let bodyHtml = "";

  if (stage === 1) {
    bodyHtml = `
      <div class="acc-stage-panel">
        <div class="acc-stage-head">
          <h2>Select the Responsible Person</h2>
          <p class="setting-desc">Choose the single suspect whose presence, attunement, and voice seal match the anomaly.</p>
        </div>
        <div class="acc-suspect-grid">
          ${suspects
            .map((s) => {
              const chosen = appState.accusationSuspectId === s.id;
              return `
                <button type="button"
                        class="acc-suspect-card ${chosen ? "is-selected" : ""}"
                        data-pick-suspect="${escapeHtml(s.id)}">
                  <div class="acc-suspect-img-wrap">
                    <img src="${escapeHtml(getSuspectPortrait(s.id))}" alt="${escapeHtml(s.name)}" />
                  </div>
                  <div class="acc-suspect-body">
                    <div class="acc-card-kicker">${escapeHtml(s.id)} &middot; ${escapeHtml(s.role)}</div>
                    <div class="acc-card-name">${escapeHtml(s.name)}</div>
                    <div class="acc-card-badges">
                      <span class="meta-stamp ${s.interviewed ? "meta-stamp--emerald" : ""}">${s.interviewed ? "Interviewed" : "Unquestioned"}</span>
                      ${s.confronted ? `<span class="meta-stamp meta-stamp--wine">Confronted</span>` : ""}
                    </div>
                  </div>
                </button>`;
            })
            .join("")}
        </div>
        <div class="acc-stage-nav">
          <span></span>
          <button type="button" class="btn btn-primary" id="btn-acc-next-1" ${!appState.accusationSuspectId ? "disabled" : ""}>
            Continue to Method &rarr;
          </button>
        </div>
      </div>`;
  } else if (stage === 2) {
    bodyHtml = `
      <div class="acc-stage-panel">
        <div class="acc-stage-head">
          <h2>Identify the Method Used</h2>
          <p class="setting-desc">Select how the thirteenth midnight chime was produced inside the sealed belfry.</p>
        </div>
        <div class="acc-method-list">
          ${methods
            .map((m) => {
              const chosen = appState.accusationMethodId === m.id;
              return `
                <button type="button"
                        class="acc-method-card ${chosen ? "is-selected" : ""}"
                        data-pick-method="${escapeHtml(m.id)}">
                  <div class="acc-method-head">
                    <span class="ev-id-pill">${escapeHtml(m.id)}</span>
                    <strong>${escapeHtml(m.name)}</strong>
                  </div>
                  <p class="setting-desc" style="margin:6px 0 0;">${escapeHtml(m.description)}</p>
                </button>`;
            })
            .join("")}
        </div>
        <div class="acc-stage-nav">
          <button type="button" class="btn btn-ghost" id="btn-acc-prev-2">&larr; Back to Suspect</button>
          <button type="button" class="btn btn-primary" id="btn-acc-next-2" ${!appState.accusationMethodId ? "disabled" : ""}>
            Continue to Proof &rarr;
          </button>
        </div>
      </div>`;
  } else if (stage === 3) {
    const linksHtml = availableLinks.length
      ? availableLinks
          .map((lnk) => {
            const checked = citedSet.has(lnk.id);
            const evA = (appState.collectedEvidence || []).find((e) => e.id === lnk.evidence_a_id);
            const evB = (appState.collectedEvidence || []).find((e) => e.id === lnk.evidence_b_id);
            const badge = lnk.constrains_suspects
              ? `<span class="meta-stamp meta-stamp--emerald">Validated Proof</span>`
              : `<span class="meta-stamp">Misleading Explained</span>`;
            return `
              <label class="acc-proof-card ${checked ? "is-selected" : ""}">
                <input type="checkbox" class="acc-proof-checkbox" value="${escapeHtml(lnk.id)}" ${checked ? "checked" : ""} />
                <div class="acc-proof-content">
                  <div class="acc-proof-top">
                    <span class="ev-id-pill">Link ${escapeHtml(lnk.id)}</span>
                    <strong>${escapeHtml(lnk.evidence_a_id)} (${escapeHtml(evA?.title || lnk.evidence_a_id)}) &harr; ${escapeHtml(lnk.evidence_b_id)} (${escapeHtml(evB?.title || lnk.evidence_b_id)})</strong>
                    <span class="meta-stamp">${escapeHtml(lnk.relation)}</span>
                    ${badge}
                  </div>
                  <p class="acc-proof-conseq">${escapeHtml(lnk.consequence)}</p>
                </div>
              </label>`;
          })
          .join("")
      : `<div class="nb-empty">
           You have not established any validated connections on the Evidence Board yet. Connect matching records on the Evidence Board before submitting proof.
           <div style="margin-top:12px;">
             <button type="button" class="btn btn-secondary btn-compact" id="btn-acc-goto-board">Open Evidence Board</button>
           </div>
         </div>`;

    bodyHtml = `
      <div class="acc-stage-panel">
        <div class="acc-stage-head">
          <h2>Cite Supporting Proof Connections</h2>
          <p class="setting-desc">Manually select the validated evidence relationships from your Evidence Board that prove your accusation.</p>
        </div>
        <div class="acc-proof-list">${linksHtml}</div>
        <div class="acc-stage-nav">
          <button type="button" class="btn btn-ghost" id="btn-acc-prev-3">&larr; Back to Method</button>
          <button type="button" class="btn btn-primary" id="btn-acc-next-3">
            Review Complete Report &rarr;
          </button>
        </div>
      </div>`;
  } else {
    const citedDetails = availableLinks.filter((l) => citedSet.has(l.id));
    const rejectionHtml = appState.accusationFeedback
      ? `
        <div class="acc-verdict-rejection" role="alert">
          <div class="contradiction-banner-top">
            <span class="contradiction-tag">Verdict Not Accepted &middot; ${escapeHtml(STATUS_LABELS[appState.accusationFeedback.status] || appState.accusationFeedback.status)}</span>
          </div>
          <p class="contradiction-banner-msg">${escapeHtml(appState.accusationFeedback.message)}</p>
        </div>`
      : "";

    bodyHtml = `
      <div class="acc-stage-panel">
        <div class="acc-stage-head">
          <h2>Review Formal Investigation Report</h2>
          <p class="setting-desc">Verify the accused party, method, and cited proof links before sealing and submitting your final accusation.</p>
        </div>

        ${rejectionHtml}

        <div class="acc-review-grid">
          <div class="acc-review-box">
            <div class="acc-review-label">Accused Suspect</div>
            <div class="acc-review-val">${selectedSuspect ? `${escapeHtml(selectedSuspect.name)} (${escapeHtml(selectedSuspect.role)})` : "None selected"}</div>
            <button type="button" class="btn-link-muted" data-acc-stage="1">Edit Suspect</button>
          </div>
          <div class="acc-review-box">
            <div class="acc-review-label">Proposed Method</div>
            <div class="acc-review-val">${selectedMethod ? `${escapeHtml(selectedMethod.name)} — ${escapeHtml(stripOuterQuotes(selectedMethod.description))}` : "None selected"}</div>
            <button type="button" class="btn-link-muted" data-acc-stage="2">Edit Method</button>
          </div>
        </div>

        <div class="acc-review-box" style="margin-top:14px;">
          <div class="acc-review-label">Cited Evidence Links (${citedDetails.length})</div>
          ${
            citedDetails.length
              ? `<ul class="acc-review-links">
                   ${citedDetails
                     .map(
                       (l) =>
                         `<li><strong>[${escapeHtml(l.id)}]</strong> ${escapeHtml(l.evidence_a_id)} &harr; ${escapeHtml(l.evidence_b_id)} (<em>${escapeHtml(l.relation)}</em>): ${escapeHtml(l.consequence)}</li>`
                     )
                     .join("")}
                 </ul>`
              : `<p class="setting-desc" style="margin:6px 0;">No proof links selected.</p>`
          }
          <button type="button" class="btn-link-muted" data-acc-stage="3">Edit Cited Proof</button>
        </div>

        <div class="acc-stage-nav" style="margin-top:20px;">
          <button type="button" class="btn btn-ghost" id="btn-acc-prev-4">&larr; Back to Proof</button>
          <button type="button"
                  class="btn btn-primary"
                  id="btn-acc-submit"
                  ${!selectedSuspect || !selectedMethod || appState.busy ? "disabled" : ""}>
            Submit Official Accusation
          </button>
        </div>
      </div>`;
  }

  container.innerHTML = `
    <div class="shell-heading-row">
      <div>
        <div class="shell-kicker">Official Investigation Report</div>
        <h1 class="shell-title">Final Accusation</h1>
        <p class="shell-subtitle">
          A correct guess without sufficient validated proof will be rejected by the Academy inquiry tribunal.
        </p>
      </div>
      <div class="ws-top-actions">
        <button type="button" class="btn btn-secondary" id="btn-acc-hint">Request Hint</button>
        <button type="button" class="btn btn-ghost" id="btn-acc-back-board">Evidence Board</button>
      </div>
    </div>

    <div id="acc-hint-banner" class="loc-notice" hidden></div>

    <div class="acc-dossier-shell">
      ${stepperHtml}
      ${bodyHtml}
    </div>`;

  bindAccusationEvents(refreshDataFn, onSolvedTransitionFn);
}

function bindAccusationEvents(refreshDataFn, onSolvedTransitionFn) {
  document.getElementById("btn-acc-back-board")?.addEventListener("click", () => {
    showShellView("board");
  });

  document.getElementById("btn-acc-goto-board")?.addEventListener("click", () => {
    showShellView("board");
  });

  document.getElementById("btn-acc-hint")?.addEventListener("click", async () => {
    if (appState.busy) {
      return;
    }
    appState.busy = true;
    try {
      const res = await api.requestHint();
      const el = document.getElementById("acc-hint-banner");
      if (el) {
        el.textContent = `Inquiry Hint (#${res.hints_used}): ${res.hint}`;
        el.hidden = false;
      }
    } catch (_) {
    } finally {
      appState.busy = false;
    }
  });

  document.querySelectorAll("[data-acc-stage]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.accusationStage = Number(btn.dataset.accStage);
      renderAccusationView(refreshDataFn, onSolvedTransitionFn);
    });
  });

  document.querySelectorAll("[data-pick-suspect]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.accusationSuspectId = btn.dataset.pickSuspect;
      appState.accusationFeedback = null;
      playRegularChime();
      renderAccusationView(refreshDataFn, onSolvedTransitionFn);
    });
  });

  document.querySelectorAll("[data-pick-method]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.accusationMethodId = btn.dataset.pickMethod;
      appState.accusationFeedback = null;
      playRegularChime();
      renderAccusationView(refreshDataFn, onSolvedTransitionFn);
    });
  });

  document.querySelectorAll(".acc-proof-checkbox").forEach((cb) => {
    cb.addEventListener("change", () => {
      const checked = Array.from(document.querySelectorAll(".acc-proof-checkbox:checked")).map(
        (el) => el.value
      );
      appState.accusationCitedLinks = checked;
      appState.accusationFeedback = null;
      cb.closest(".acc-proof-card")?.classList.toggle("is-selected", cb.checked);
    });
  });

  document.getElementById("btn-acc-next-1")?.addEventListener("click", () => {
    appState.accusationStage = 2;
    renderAccusationView(refreshDataFn, onSolvedTransitionFn);
  });
  document.getElementById("btn-acc-prev-2")?.addEventListener("click", () => {
    appState.accusationStage = 1;
    renderAccusationView(refreshDataFn, onSolvedTransitionFn);
  });
  document.getElementById("btn-acc-next-2")?.addEventListener("click", () => {
    appState.accusationStage = 3;
    renderAccusationView(refreshDataFn, onSolvedTransitionFn);
  });
  document.getElementById("btn-acc-prev-3")?.addEventListener("click", () => {
    appState.accusationStage = 2;
    renderAccusationView(refreshDataFn, onSolvedTransitionFn);
  });
  document.getElementById("btn-acc-next-3")?.addEventListener("click", () => {
    appState.accusationStage = 4;
    renderAccusationView(refreshDataFn, onSolvedTransitionFn);
  });
  document.getElementById("btn-acc-prev-4")?.addEventListener("click", () => {
    appState.accusationStage = 3;
    renderAccusationView(refreshDataFn, onSolvedTransitionFn);
  });

  document.getElementById("btn-acc-submit")?.addEventListener("click", async () => {
    if (appState.busy || !appState.accusationSuspectId || !appState.accusationMethodId) {
      return;
    }
    appState.busy = true;
    appState.accusationFeedback = null;
    try {
      const res = await api.accuse(
        appState.accusationSuspectId,
        appState.accusationMethodId,
        appState.accusationCitedLinks || []
      );
      if (res.solved) {
        playThirteenthChime();
        appState.resolutionAnimatePending = true;
        appState.resolutionRevealed = false;
        if (refreshDataFn) {
          await refreshDataFn();
        }
        if (onSolvedTransitionFn) {
          await onSolvedTransitionFn();
        } else {
          showShellView("resolution");
        }
      } else {
        appState.accusationFeedback = {
          status: res.status || "REJECTED",
          message: res.message || "Accusation did not pass tribunal proof verification.",
        };
        if (refreshDataFn) {
          await refreshDataFn();
        }
        renderAccusationView(refreshDataFn, onSolvedTransitionFn);
      }
    } catch (err) {
      appState.accusationFeedback = {
        status: err.code || "ERROR",
        message: err.message,
      };
      renderAccusationView(refreshDataFn, onSolvedTransitionFn);
    } finally {
      appState.busy = false;
    }
  });
}
