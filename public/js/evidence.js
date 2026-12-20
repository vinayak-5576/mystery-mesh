/* Evidence inspection overlay controller (renders verbatim backend record data). */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { playDiscoveryTone, playRegularChime } from "./audio.js?v=5d";
import { openModal, closeModal, showShellView } from "./navigation.js?v=5d";
import { escapeHtml, getEvidenceMeta } from "./utils.js?v=5d";

function renderArtifactIllustration(meta, ev) {
  switch (meta.icon) {
    case "photo":
      return `
        <div class="ev-visual ev-visual--photo">
          <svg viewBox="0 0 120 72" aria-hidden="true">
            <rect x="8" y="6" width="104" height="60" fill="none" stroke="currentColor" stroke-width="1.4" />
            <rect x="16" y="13" width="88" height="40" fill="rgba(201,169,110,0.08)" stroke="currentColor" stroke-width="1" />
            <circle cx="38" cy="30" r="5" fill="none" stroke="currentColor" stroke-width="1.2" />
            <circle cx="60" cy="28" r="5.5" fill="none" stroke="currentColor" stroke-width="1.2" />
            <circle cx="82" cy="30" r="5" fill="none" stroke="currentColor" stroke-width="1.2" />
            <path d="M28 49 Q38 38 48 49 M49 49 Q60 36 71 49 M72 49 Q82 38 92 49" fill="none" stroke="currentColor" stroke-width="1.2" />
          </svg>
          <span>Sepia Gelatin Plate</span>
        </div>`;
    case "waveform":
      return `
        <div class="ev-visual ev-visual--recording">
          <svg viewBox="0 0 160 64" aria-hidden="true">
            <line x1="10" y1="32" x2="150" y2="32" stroke="currentColor" stroke-width="0.9" opacity="0.5" />
            <path d="M12 32 L20 26 L26 38 L34 18 L40 44 L48 12 L56 52 L64 20 L72 42 L80 28 L88 36 L96 15 L104 49 L112 22 L120 40 L128 29 L136 34 L148 32"
                  fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" />
          </svg>
          <span>Brass Acoustic Cylinder Resonance</span>
        </div>`;
    case "certificate":
      return `
        <div class="ev-visual ev-visual--certificate">
          <svg class="ev-cert-seal" aria-hidden="true"><use href="#icon-wax-seal"></use></svg>
          <span>Stamped Official Academy Exemption</span>
        </div>`;
    case "seal":
    case "ledger":
    case "scroll":
      return `
        <div class="ev-visual ev-visual--register">
          <svg viewBox="0 0 120 64" aria-hidden="true">
            <rect x="16" y="8" width="88" height="48" rx="2" fill="none" stroke="currentColor" stroke-width="1.4" />
            <line x1="60" y1="8" x2="60" y2="56" stroke="currentColor" stroke-width="1.1" opacity="0.7" />
            <line x1="24" y1="20" x2="52" y2="20" stroke="currentColor" stroke-width="1.1" />
            <line x1="24" y1="28" x2="50" y2="28" stroke="currentColor" stroke-width="1.1" />
            <line x1="24" y1="36" x2="48" y2="36" stroke="currentColor" stroke-width="1.1" />
            <line x1="68" y1="20" x2="96" y2="20" stroke="currentColor" stroke-width="1.1" />
            <line x1="68" y1="28" x2="94" y2="28" stroke="currentColor" stroke-width="1.1" />
            <line x1="68" y1="36" x2="92" y2="36" stroke="currentColor" stroke-width="1.1" />
          </svg>
          <span>${escapeHtml(meta.typeLabel)} &middot; ${escapeHtml(ev.id)}</span>
        </div>`;
    default:
      return `
        <div class="ev-visual ev-visual--physical">
          <svg viewBox="0 0 120 64" aria-hidden="true">
            <circle cx="60" cy="32" r="20" fill="none" stroke="currentColor" stroke-width="1.4" stroke-dasharray="3 2" />
            <polygon points="60,16 65,28 77,32 65,36 60,48 55,36 43,32 55,28" fill="none" stroke="currentColor" stroke-width="1.3" />
          </svg>
          <span>Physical Scene Specimen</span>
        </div>`;
  }
}

export function renderEvidenceOverlay(evidenceData, isNew = false) {
  const host = document.getElementById("evidence-modal-body");
  if (!host || !evidenceData) {
    return;
  }
  const meta = getEvidenceMeta(evidenceData.id);
  appState.activeModalEvidence = evidenceData;

  const badgeText = isNew
    ? "Newly Collected \u00b7 Added to Notebook"
    : "Collected \u00b7 Recorded in Notebook";

  host.innerHTML = `
    <div class="ev-overlay-card ev-category-${escapeHtml(meta.category.toLowerCase())}">
      <div class="ev-overlay-top">
        <div class="ev-id-group">
          <span class="ev-id-pill">${escapeHtml(evidenceData.id)}</span>
          <span class="ev-type-label">${escapeHtml(meta.typeLabel)}</span>
        </div>
        <span class="meta-stamp ${isNew ? "meta-stamp--wine" : ""}">${escapeHtml(badgeText)}</span>
      </div>

      <h2 id="evidence-modal-title" class="ev-overlay-title">${escapeHtml(evidenceData.title)}</h2>
      <p class="ev-overlay-loc">Discovered in: <strong>${escapeHtml(evidenceData.location_name || evidenceData.location_id)}</strong></p>

      ${renderArtifactIllustration(meta, evidenceData)}

      <div class="ev-record-sheet">
        <div class="ev-record-heading">Recorded Examination Notes</div>
        <p class="ev-record-text">${escapeHtml(evidenceData.text)}</p>
      </div>

      <div class="ev-overlay-actions">
        <button type="button" class="btn btn-secondary" id="btn-ev-goto-notebook">
          <svg><use href="#icon-notebook"></use></svg>
          <span>Review in Notebook</span>
        </button>
        <button type="button" class="btn btn-primary" data-close-evidence>
          <span>Return to Investigation</span>
        </button>
      </div>
    </div>`;

  host.querySelector("[data-close-evidence]")?.addEventListener("click", () => {
    closeModal("modal-evidence");
  });
  host.querySelector("#btn-ev-goto-notebook")?.addEventListener("click", () => {
    closeModal("modal-evidence");
    appState.notebookTab = "evidence";
    showShellView("notebook");
    window.dispatchEvent(new CustomEvent("mm:view-updated"));
  });

  openModal("modal-evidence");
}

export async function inspectAndOpenEvidence(evidenceId, onAfterUpdate) {
  if (appState.busy) {
    return;
  }
  appState.busy = true;
  try {
    const res = await api.inspectEvidence(evidenceId);
    const ev = res.evidence;
    const isNew = Boolean(ev.newly_discovered);
    if (isNew) {
      playDiscoveryTone();
    } else {
      playRegularChime();
    }
    if (onAfterUpdate) {
      await onAfterUpdate();
    }
    renderEvidenceOverlay(ev, isNew);
  } catch (err) {
    appState.locationNotice = { type: "error", text: err.message };
    if (onAfterUpdate) {
      await onAfterUpdate();
    }
  } finally {
    appState.busy = false;
  }
}

export function openCollectedEvidenceModal(evidenceObj) {
  if (!evidenceObj) {
    return;
  }
  playRegularChime();
  renderEvidenceOverlay(evidenceObj, false);
}
