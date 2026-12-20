/* Shared Unverified Hypothesis Creation, Rendering & Removal Helpers. */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { playDiscoveryTone } from "./audio.js?v=5d";
import { escapeHtml } from "./utils.js?v=5d";

export async function submitHypothesis(evidenceId, suspectId, note, onAfterUpdate, onFeedback) {
  if (appState.busy) {
    return false;
  }
  if (appState.gameState?.solved) {
    if (onFeedback) {
      onFeedback("Case is solved; hypotheses are read-only.");
    }
    return false;
  }
  appState.busy = true;
  try {
    const created = await api.createHypothesis(evidenceId, suspectId, note);
    playDiscoveryTone();
    if (onAfterUpdate) {
      await onAfterUpdate();
    }
    if (onFeedback) {
      onFeedback(`Pinned unverified hypothesis H${String(created.id).padStart(2, "0")} (${created.evidence_id} -> ${created.suspect_id}).`);
    }
    return true;
  } catch (err) {
    if (onFeedback) {
      onFeedback(err.message);
    }
    return false;
  } finally {
    appState.busy = false;
  }
}

export async function deleteHypothesis(hypothesisId, onAfterUpdate, onFeedback) {
  if (appState.busy || appState.gameState?.solved) {
    return false;
  }
  appState.busy = true;
  try {
    await api.removeHypothesis(Number(hypothesisId));
    if (onAfterUpdate) {
      await onAfterUpdate();
    }
    if (onFeedback) {
      onFeedback(`Removed unverified hypothesis H${String(hypothesisId).padStart(2, "0")}.`);
    }
    return true;
  } catch (err) {
    if (onFeedback) {
      onFeedback(err.message);
    }
    return false;
  } finally {
    appState.busy = false;
  }
}

export function buildHypothesisFormHtml(idPrefix, defaultEvidenceId = "", defaultSuspectId = "") {
  const solved = Boolean(appState.gameState?.solved);
  const collected = appState.collectedEvidence || [];
  const suspects = appState.suspects || [];

  if (solved) {
    return `<div class="hyp-locked-note">Hypotheses are locked after the case is solved.</div>`;
  }
  if (!collected.length) {
    return `<div class="hyp-locked-note">Collect at least one evidence record in Academy locations to form a working hypothesis.</div>`;
  }

  return `
    <form class="hyp-form" id="${escapeHtml(idPrefix)}-form">
      <div class="hyp-form-row">
        <label class="hyp-field">
          <span>Evidence</span>
          <select id="${escapeHtml(idPrefix)}-ev" class="nb-select">
            ${collected
              .map(
                (ev) =>
                  `<option value="${escapeHtml(ev.id)}" ${defaultEvidenceId === ev.id ? "selected" : ""}>${escapeHtml(ev.id)} &mdash; ${escapeHtml(ev.title)}</option>`
              )
              .join("")}
          </select>
        </label>
        <label class="hyp-field">
          <span>Suspect</span>
          <select id="${escapeHtml(idPrefix)}-susp" class="nb-select">
            ${suspects
              .map(
                (s) =>
                  `<option value="${escapeHtml(s.id)}" ${defaultSuspectId === s.id ? "selected" : ""}>${escapeHtml(s.id)} &mdash; ${escapeHtml(s.name)}</option>`
              )
              .join("")}
          </select>
        </label>
      </div>
      <label class="hyp-field">
        <span>Working Theory Note (Optional)</span>
        <input id="${escapeHtml(idPrefix)}-note"
               class="nb-input"
               style="padding-left:12px;"
               type="text"
               maxlength="140"
               placeholder="e.g., Scarf matches Dev's choir colours..." />
      </label>
      <div class="hyp-form-actions">
        <span class="hyp-isolation-hint">Unverified hypotheses never alter validated deductions or the final verdict.</span>
        <button type="submit" class="btn btn-secondary btn-compact">Pin Unverified Thread</button>
      </div>
    </form>`;
}

export function bindHypothesisForm(idPrefix, onAfterUpdate, onFeedback) {
  const form = document.getElementById(`${idPrefix}-form`);
  if (!form) {
    return;
  }
  form.addEventListener("submit", async (ev) => {
    ev.preventDefault();
    const evId = document.getElementById(`${idPrefix}-ev`)?.value || "";
    const suspId = document.getElementById(`${idPrefix}-susp`)?.value || "";
    const note = document.getElementById(`${idPrefix}-note`)?.value?.trim() || "";
    await submitHypothesis(evId, suspId, note, onAfterUpdate, onFeedback);
  });
}

export function buildHypothesesCardsHtml(hypotheses, { showFocusButton = false } = {}) {
  const solved = Boolean(appState.gameState?.solved);
  const suspects = appState.suspects || [];
  const evList = appState.collectedEvidence || [];

  if (!hypotheses || !hypotheses.length) {
    return `<div class="nb-empty">No working hypotheses pinned yet. Hypotheses help you track theories separately from verified board proof.</div>`;
  }

  return hypotheses
    .map((h) => {
      const sObj = suspects.find((s) => s.id === h.suspect_id);
      const eObj = evList.find((e) => e.id === h.evidence_id);
      const hCode = `H${String(h.id).padStart(2, "0")}`;
      return `
        <article class="hyp-card">
          <div class="hyp-card-top">
            <div class="hyp-card-ids">
              <span class="meta-stamp meta-stamp--amber">${escapeHtml(hCode)} &middot; Unverified</span>
              <strong>${escapeHtml(h.evidence_id)}${eObj ? ` (${escapeHtml(eObj.title)})` : ""}</strong>
              <span class="hyp-arrow">&dash;&dash;&rsaquo;</span>
              <strong>${escapeHtml(sObj ? sObj.name : h.suspect_id)}</strong>
            </div>
            <div class="hyp-card-actions">
              ${
                showFocusButton
                  ? `<button type="button" class="btn btn-ghost btn-compact" data-hyp-focus="${escapeHtml(String(h.id))}">Locate Thread</button>`
                  : ""
              }
              ${
                !solved
                  ? `<button type="button" class="btn btn-ghost btn-compact" data-hyp-remove="${escapeHtml(String(h.id))}">Remove</button>`
                  : ""
              }
            </div>
          </div>
          <p class="hyp-card-note">${escapeHtml(h.note || "Tentative suspect association")}</p>
        </article>`;
    })
    .join("");
}
