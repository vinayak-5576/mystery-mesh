/* Suspect Dossiers gallery screen (never leaks private alibis or guilt before interview). */
import { appState } from "./state.js?v=5d";
import { openInterrogationForSuspect } from "./interrogation.js?v=5d";
import { showShellView } from "./navigation.js?v=5d";
import { escapeHtml, getSuspectPortrait, stripOuterQuotes } from "./utils.js?v=5d";

export function renderSuspectsView(refreshDataFn) {
  const container = document.getElementById("view-suspects-root");
  if (!container) {
    return;
  }

  const suspects = appState.suspects || [];
  if (!suspects.length) {
    container.innerHTML = `<div class="shell-panel"><p class="setting-desc">No suspect dossiers loaded.</p></div>`;
    return;
  }

  const cardsHtml = suspects
    .map((s) => {
      const portrait = getSuspectPortrait(s.id);
      const interviewedBadge = s.interviewed
        ? `<span class="meta-stamp meta-stamp--emerald">Interviewed</span>`
        : `<span class="meta-stamp">Not Yet Questioned</span>`;
      const confrontedBadge = s.confronted
        ? `<span class="meta-stamp meta-stamp--wine">Confronted</span>`
        : "";

      const alibiSection =
        s.interviewed && s.alibi_summary
          ? `<div class="dossier-alibi">
               <span class="dossier-alibi-label">Recorded Alibi Summary:</span>
               <span>${escapeHtml(s.alibi_summary)}</span>
             </div>`
          : `<div class="dossier-alibi dossier-alibi--locked">
               <span class="dossier-alibi-label">Alibi:</span>
               <span>Not yet obtained — question ${escapeHtml(s.name)} in interrogation.</span>
             </div>`;

      return `
        <article class="suspect-dossier-card">
          <div class="suspect-portrait-col">
            <div class="suspect-portrait-frame">
              <img class="suspect-portrait-img"
                   src="${escapeHtml(portrait)}"
                   alt="Portrait of ${escapeHtml(s.name)}, ${escapeHtml(s.role)}" />
            </div>
            <div class="suspect-status-stack">
              ${interviewedBadge}
              ${confrontedBadge}
            </div>
          </div>

          <div class="suspect-info-col">
            <div>
              <div class="suspect-dossier-id">${escapeHtml(s.id)} &middot; ${escapeHtml(s.role)}</div>
              <h2 class="suspect-dossier-name">${escapeHtml(s.name)}</h2>
              <p class="suspect-dossier-bg">${escapeHtml(s.background || "")}</p>
            </div>

            <blockquote class="suspect-statement-quote">
              <span class="quote-caption">Initial Public Statement</span>
              &ldquo;${escapeHtml(stripOuterQuotes(s.statement))}&rdquo;
            </blockquote>

            ${alibiSection}

            <div class="suspect-dossier-actions">
              <button type="button"
                      class="btn btn-primary"
                      data-interrogate-suspect="${escapeHtml(s.id)}">
                ${s.interviewed ? "Resume Interrogation" : "Begin Interrogation"}
              </button>
            </div>
          </div>
        </article>`;
    })
    .join("");

  container.innerHTML = `
    <div class="shell-heading-row">
      <div>
        <div class="shell-kicker">Persons of Interest</div>
        <h1 class="shell-title">Suspect Dossiers</h1>
        <p class="shell-subtitle">
          Examine personal backgrounds, test initial statements, and confront contradictions when records conflict.
        </p>
      </div>
      <button type="button" class="btn btn-ghost" id="btn-suspects-back-overview">Back to Overview</button>
    </div>

    <div class="suspects-dossier-grid">
      ${cardsHtml}
    </div>`;

  document.getElementById("btn-suspects-back-overview")?.addEventListener("click", () => {
    showShellView("overview");
  });

  container.querySelectorAll("[data-interrogate-suspect]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      await openInterrogationForSuspect(btn.dataset.interrogateSuspect, refreshDataFn);
    });
  });
}
