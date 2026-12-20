/* Cinematic Suspect Interrogation & Contradiction Presentation View. */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { playContradictionTone, playRegularChime } from "./audio.js?v=5d";
import { showShellView } from "./navigation.js?v=5d";
import { escapeHtml, getSuspectPortrait, stripOuterQuotes } from "./utils.js?v=5d";

function pushHistoryEntry(entry) {
  appState.interrogationHistory.push(entry);
  if (appState.interrogationHistory.length > 30) {
    appState.interrogationHistory.shift();
  }
}

export async function openInterrogationForSuspect(suspectId, refreshDataFn) {
  if (appState.busy) {
    return;
  }
  appState.busy = true;
  appState.selectedSuspectId = suspectId;
  appState.presentFeedback = null;
  appState.recentContradiction = null;

  try {
    const node = await api.startInterrogation(suspectId);
    appState.currentDialogueNode = node;
    appState.interrogationHistory = [];
    pushHistoryEntry({
      kind: "speaker",
      suspectName: (appState.suspects.find((s) => s.id === suspectId) || {}).name || suspectId,
      line: node.speaker_line,
      finding: node.finding_note,
      isConfrontation: Boolean(node.is_confrontation_node),
    });

    playRegularChime();
    if (refreshDataFn) {
      await refreshDataFn();
    }
    showShellView("interrogation", true, suspectId);
    renderInterrogationView(refreshDataFn);
  } catch (err) {
    appState.presentFeedback = { ok: false, text: err.message };
  } finally {
    appState.busy = false;
  }
}

export function renderInterrogationView(refreshDataFn) {
  const container = document.getElementById("view-interrogation-root");
  if (!container) {
    return;
  }

  const suspect =
    (appState.suspects || []).find((s) => s.id === appState.selectedSuspectId) ||
    (appState.suspects || [])[0];

  if (!suspect) {
    container.innerHTML = `<div class="shell-panel"><p class="setting-desc">No suspect selected.</p></div>`;
    return;
  }

  const node = appState.currentDialogueNode;
  if (!node || node.suspect_id !== suspect.id) {
    container.innerHTML = `
      <div class="shell-heading-row">
        <div>
          <div class="shell-kicker">Interrogation Chamber</div>
          <h1 class="shell-title">${escapeHtml(suspect.name)}</h1>
        </div>
        <button type="button" class="btn btn-secondary" id="btn-int-back-suspects">All Suspects</button>
      </div>
      <div class="shell-panel">
        <p class="setting-desc">Session ready to resume with ${escapeHtml(suspect.name)}.</p>
        <button type="button" class="btn btn-primary" id="btn-int-init-now">Enter Interrogation Room</button>
      </div>`;
    document.getElementById("btn-int-back-suspects")?.addEventListener("click", () => showShellView("suspects"));
    document.getElementById("btn-int-init-now")?.addEventListener("click", () =>
      openInterrogationForSuspect(suspect.id, refreshDataFn)
    );
    return;
  }

  const portrait = getSuspectPortrait(suspect.id);
  const collected = appState.collectedEvidence || [];
  const suspectContradictions = (appState.contradictionsData?.confirmed || []).filter(
    (c) => c.suspect_id === suspect.id
  );

  const contradictionAlertHtml = appState.recentContradiction
    ? `
      <div class="contradiction-banner" role="alert">
        <div class="contradiction-banner-top">
          <span class="contradiction-tag">Contradiction Uncovered &middot; ${escapeHtml(appState.recentContradiction.contradiction_id)}</span>
          <button type="button" class="btn-link-muted" id="btn-dismiss-contradiction">Acknowledge</button>
        </div>
        <p class="contradiction-banner-msg">${escapeHtml(appState.recentContradiction.message)}</p>
        ${
          appState.recentContradiction.finding_text
            ? `<div class="contradiction-finding-box">
                 <strong>Unlocked Finding (${escapeHtml(appState.recentContradiction.evidence_id)}):</strong>
                 ${escapeHtml(appState.recentContradiction.finding_text)}
               </div>`
            : ""
        }
      </div>`
    : "";

  const choicesHtml = (node.choices || []).length
    ? (node.choices || [])
        .map((ch) => {
          if (ch.unlocked) {
            return `
              <button type="button"
                      class="dialogue-choice-btn"
                      data-choice-idx="${ch.choice_index}">
                <span class="choice-bullet">&rarr;</span>
                <span class="choice-text">${escapeHtml(ch.label)}</span>
              </button>`;
          }
          return `
            <button type="button"
                    class="dialogue-choice-btn is-locked"
                    disabled
                    aria-disabled="true">
              <span class="choice-bullet">
                <svg width="14" height="14" aria-hidden="true"><use href="#icon-lock"></use></svg>
              </span>
              <span class="choice-text">
                ${escapeHtml(ch.label)}
                <span class="choice-lock-hint">${escapeHtml(ch.locked_hint || "Requires additional evidence or discovery.")}</span>
              </span>
            </button>`;
        })
        .join("")
    : `<div class="dialogue-end-note">
         End of this line of questioning. You may present collected evidence, revisit the start of ${escapeHtml(suspect.name)}'s interview, or question another suspect.
       </div>`;

  const evidenceButtonsHtml = collected.length
    ? collected
        .map(
          (ev) => `
          <button type="button"
                  class="present-ev-chip"
                  data-present-ev="${escapeHtml(ev.id)}"
                  title="Present ${escapeHtml(ev.id)}: ${escapeHtml(ev.title)}">
            <span class="present-ev-id">${escapeHtml(ev.id)}</span>
            <span class="present-ev-name">${escapeHtml(ev.title)}</span>
          </button>`
        )
        .join("")
    : `<p class="setting-desc" style="margin:0;">No evidence collected yet. Examine Academy locations first to gather records to present.</p>`;

  const presentMsgHtml = appState.presentFeedback
    ? `<div class="present-feedback ${appState.presentFeedback.ok ? "is-match" : "is-mismatch"}">
         ${escapeHtml(appState.presentFeedback.text)}
       </div>`
    : "";

  const historyHtml = appState.interrogationHistory
    .slice()
    .reverse()
    .map((item) => {
      if (item.kind === "player") {
        return `<div class="transcript-entry transcript-entry--player"><strong>Detective:</strong> ${escapeHtml(item.line)}</div>`;
      }
      if (item.kind === "contradiction") {
        return `<div class="transcript-entry transcript-entry--contradiction"><strong>Contradiction Confirmed:</strong> ${escapeHtml(item.line)}</div>`;
      }
      return `
        <div class="transcript-entry transcript-entry--speaker">
          <div><strong>${escapeHtml(item.suspectName)}:</strong> &ldquo;${escapeHtml(stripOuterQuotes(item.line))}&rdquo;</div>
          ${item.finding ? `<div class="transcript-finding">Finding: ${escapeHtml(item.finding)}</div>` : ""}
        </div>`;
    })
    .join("");

  const switchButtonsHtml = (appState.suspects || [])
    .map(
      (s) => `
      <button type="button"
              class="btn btn-ghost btn-compact ${s.id === suspect.id ? "is-current-suspect" : ""}"
              data-switch-suspect="${escapeHtml(s.id)}">
        ${escapeHtml(s.name)}
      </button>`
    )
    .join("");

  container.innerHTML = `
    <div class="shell-heading-row">
      <div>
        <div class="shell-kicker">Interrogation Chamber &middot; ${escapeHtml(suspect.id)}</div>
        <h1 class="shell-title">${escapeHtml(suspect.name)}</h1>
      </div>
      <div class="int-top-actions">
        <div class="int-suspect-pills" aria-label="Switch suspect">${switchButtonsHtml}</div>
        <button type="button" class="btn btn-secondary" id="btn-int-back-suspects">Suspect Dossiers</button>
      </div>
    </div>

    <div class="int-stage-grid">
      <aside class="int-portrait-pane">
        <div class="int-portrait-frame ${node.is_confrontation_node ? "is-confronted-glow" : ""}">
          <img class="int-portrait-img"
               src="${escapeHtml(portrait)}"
               alt="Portrait of ${escapeHtml(suspect.name)}" />
          <div class="int-portrait-caption">
            <div class="int-portrait-name">${escapeHtml(suspect.name)}</div>
            <div class="int-portrait-role">${escapeHtml(suspect.role)}</div>
          </div>
        </div>

        <div class="int-suspect-meta">
          <div class="int-status-row">
            <span class="meta-stamp meta-stamp--emerald">In Questioning</span>
            ${suspect.confronted ? `<span class="meta-stamp meta-stamp--wine">Confronted (${suspectContradictions.length})</span>` : ""}
          </div>
          ${
            suspect.interviewed && suspect.alibi_summary
              ? `<p class="int-alibi-note"><strong>Stated Alibi:</strong> ${escapeHtml(suspect.alibi_summary)}</p>`
              : ""
          }
          <button type="button" class="btn btn-ghost btn-full" id="btn-int-restart-root">
            Return to Opening Statement
          </button>
        </div>
      </aside>

      <div class="int-dialogue-pane">
        ${contradictionAlertHtml}

        <div class="dialogue-speech-card ${node.is_confrontation_node ? "is-confrontation" : ""}">
          <div class="dialogue-speech-head">
            <span class="dialogue-speaker-tag">
              ${escapeHtml(suspect.name)} ${node.is_confrontation_node ? "&middot; Post-Confrontation" : ""}
            </span>
            ${
              appState.gameState?.mode === "dsa_lab"
                ? `<span class="dialogue-node-code">${escapeHtml(node.node_id)}</span>`
                : ""
            }
          </div>
          <p class="dialogue-speaker-line">&ldquo;${escapeHtml(stripOuterQuotes(node.speaker_line))}&rdquo;</p>
          ${
            node.finding_note
              ? `<div class="dialogue-finding-callout">
                   <strong>Key Finding Noted:</strong> ${escapeHtml(node.finding_note)}
                 </div>`
              : ""
          }
        </div>

        <div class="dialogue-choices-block">
          <div class="dialogue-sublabel">Select Question or Response</div>
          <div class="dialogue-choices-list">
            ${choicesHtml}
          </div>
        </div>

        <div class="present-evidence-block">
          <div class="dialogue-sublabel">Present Evidence Against This Claim</div>
          <div class="present-ev-grid">
            ${evidenceButtonsHtml}
          </div>
          ${presentMsgHtml}
        </div>

        <div class="int-history-block">
          <div class="dialogue-sublabel">Current Interview Log</div>
          <div class="int-history-scroll">
            ${historyHtml || '<p class="setting-desc">No statements recorded in this exchange yet.</p>'}
          </div>
        </div>
      </div>
    </div>`;

  document.getElementById("btn-int-back-suspects")?.addEventListener("click", () => {
    showShellView("suspects");
  });

  document.getElementById("btn-int-restart-root")?.addEventListener("click", () => {
    openInterrogationForSuspect(suspect.id, refreshDataFn);
  });

  document.getElementById("btn-dismiss-contradiction")?.addEventListener("click", () => {
    appState.recentContradiction = null;
    renderInterrogationView(refreshDataFn);
  });

  container.querySelectorAll("[data-switch-suspect]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const targetId = btn.dataset.switchSuspect;
      if (targetId !== suspect.id) {
        openInterrogationForSuspect(targetId, refreshDataFn);
      }
    });
  });

  container.querySelectorAll("[data-choice-idx]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      if (appState.busy) {
        return;
      }
      const idx = Number(btn.dataset.choiceIdx);
      const chosenLabel = btn.querySelector(".choice-text")?.textContent || "Follow-up question";
      appState.busy = true;
      appState.presentFeedback = null;
      appState.recentContradiction = null;

      try {
        pushHistoryEntry({ kind: "player", line: chosenLabel });
        const nextNode = await api.chooseDialogue(node.node_id, idx);
        appState.currentDialogueNode = nextNode;
        pushHistoryEntry({
          kind: "speaker",
          suspectName: suspect.name,
          line: nextNode.speaker_line,
          finding: nextNode.finding_note,
          isConfrontation: Boolean(nextNode.is_confrontation_node),
        });
        playRegularChime();
        if (refreshDataFn) {
          await refreshDataFn();
        }
        renderInterrogationView(refreshDataFn);
      } catch (err) {
        appState.presentFeedback = { ok: false, text: err.message };
        renderInterrogationView(refreshDataFn);
      } finally {
        appState.busy = false;
      }
    });
  });

  container.querySelectorAll("[data-present-ev]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      if (appState.busy) {
        return;
      }
      const evId = btn.dataset.presentEv;
      appState.busy = true;
      appState.presentFeedback = null;

      try {
        const res = await api.presentEvidence(suspect.id, node.node_id, evId);
        if (res.matched) {
          playContradictionTone();
          appState.recentContradiction = {
            contradiction_id: res.contradiction_id,
            evidence_id: evId,
            message: res.message,
            finding_text: res.finding_text,
          };
          pushHistoryEntry({
            kind: "contradiction",
            line: `${evId} contradicted ${suspect.name}'s claim — ${res.finding_text || res.message}`,
          });
          if (res.unlocked_node) {
            appState.currentDialogueNode = res.unlocked_node;
            pushHistoryEntry({
              kind: "speaker",
              suspectName: suspect.name,
              line: res.unlocked_node.speaker_line,
              finding: res.unlocked_node.finding_note,
              isConfrontation: Boolean(res.unlocked_node.is_confrontation_node),
            });
          }
          if (refreshDataFn) {
            await refreshDataFn();
          }
        } else {
          appState.presentFeedback = { ok: false, text: res.message };
        }
        renderInterrogationView(refreshDataFn);
      } catch (err) {
        appState.presentFeedback = { ok: false, text: err.message };
        renderInterrogationView(refreshDataFn);
      } finally {
        appState.busy = false;
      }
    });
  });
}
