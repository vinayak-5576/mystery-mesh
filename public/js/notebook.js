/* Detective Notebook journal UI showing only legitimately discovered records, findings, and working hypotheses. */
import { appState } from "./state.js?v=5d";
import { openCollectedEvidenceModal } from "./evidence.js?v=5d";
import { showShellView } from "./navigation.js?v=5d";
import {
  bindHypothesisForm,
  buildHypothesesCardsHtml,
  buildHypothesisFormHtml,
  deleteHypothesis,
} from "./hypotheses.js?v=5d";
import { escapeHtml, getEvidenceMeta, stripOuterQuotes } from "./utils.js?v=5d";

const TABS = [
  { id: "evidence", label: "Collected Evidence" },
  { id: "statements", label: "Suspect Statements" },
  { id: "findings", label: "Interview Findings" },
  { id: "contradictions", label: "Confirmed Contradictions" },
  { id: "hypotheses", label: "Hypotheses" },
  { id: "objectives", label: "Case Objectives" },
];

function suspectName(suspectId) {
  const s = (appState.suspects || []).find((item) => item.id === suspectId);
  return s ? `${s.name} (${s.role})` : suspectId;
}

function renderEvidenceTab() {
  const collected = appState.collectedEvidence || [];
  const search = (appState.notebookSearch || "").trim().toLowerCase();
  const locFilter = appState.notebookLocationFilter || "all";
  const typeFilter = appState.notebookTypeFilter || "all";

  const locationsList = appState.locations || [];
  const categories = ["Register", "Physical", "Certificate", "Photograph", "Recording"];

  const filtered = collected.filter((ev) => {
    const meta = getEvidenceMeta(ev.id);
    if (locFilter !== "all" && ev.location_id !== locFilter) {
      return false;
    }
    if (typeFilter !== "all" && meta.category !== typeFilter) {
      return false;
    }
    if (search) {
      const hay = `${ev.id} ${ev.title} ${ev.text} ${ev.location_name}`.toLowerCase();
      if (!hay.includes(search)) {
        return false;
      }
    }
    return true;
  });

  const controlsHtml = `
    <div class="nb-filter-bar">
      <div class="nb-search-wrap">
        <svg class="nb-search-icon" aria-hidden="true"><use href="#icon-search"></use></svg>
        <input id="nb-search-input"
               class="nb-input"
               type="search"
               placeholder="Search collected evidence..."
               value="${escapeHtml(appState.notebookSearch)}" />
      </div>
      <select id="nb-loc-select" class="nb-select" aria-label="Filter by location">
        <option value="all" ${locFilter === "all" ? "selected" : ""}>All Locations</option>
        ${locationsList
          .map(
            (l) =>
              `<option value="${escapeHtml(l.id)}" ${locFilter === l.id ? "selected" : ""}>${escapeHtml(l.name)}</option>`
          )
          .join("")}
      </select>
      <select id="nb-type-select" class="nb-select" aria-label="Filter by evidence type">
        <option value="all" ${typeFilter === "all" ? "selected" : ""}>All Types</option>
        ${categories
          .map(
            (cat) =>
              `<option value="${escapeHtml(cat)}" ${typeFilter === cat ? "selected" : ""}>${escapeHtml(cat)}</option>`
          )
          .join("")}
      </select>
    </div>`;

  if (!collected.length) {
    return `${controlsHtml}
      <div class="nb-empty">
        No evidence collected yet. Visit the Bell tower, Archive, or Choir room to inspect records.
      </div>`;
  }

  if (!filtered.length) {
    return `${controlsHtml}
      <div class="nb-empty">No collected records match the active search or filters.</div>`;
  }

  const cards = filtered
    .map((ev) => {
      const meta = getEvidenceMeta(ev.id);
      return `
        <article class="nb-evidence-card">
          <div class="nb-ev-head">
            <span class="ev-id-pill">${escapeHtml(ev.id)}</span>
            <span class="meta-stamp">${escapeHtml(meta.category)}</span>
          </div>
          <h3 class="nb-ev-title">${escapeHtml(ev.title)}</h3>
          <div class="nb-ev-loc">${escapeHtml(ev.location_name || ev.location_id)}</div>
          <p class="nb-ev-text">${escapeHtml(ev.text)}</p>
          <button type="button" class="btn btn-secondary btn-compact" data-nb-open-ev="${escapeHtml(ev.id)}">
            Inspect Record
          </button>
        </article>`;
    })
    .join("");

  return `${controlsHtml}<div class="nb-evidence-grid">${cards}</div>`;
}

function renderStatementsTab() {
  const suspects = appState.suspects || [];
  const recorded = appState.contradictionsData?.recorded_statements || [];

  const cards = suspects
    .map((s) => {
      const notesForSuspect = recorded.filter((r) => r.suspect_id === s.id);
      return `
        <article class="nb-statement-card">
          <div class="nb-stmt-head">
            <div>
              <h3 class="nb-ev-title">${escapeHtml(s.name)} &mdash; ${escapeHtml(s.role)}</h3>
            </div>
            <div class="nb-stmt-badges">
              <span class="meta-stamp ${s.interviewed ? "meta-stamp--emerald" : ""}">
                ${s.interviewed ? "Interviewed" : "Not Yet Interviewed"}
              </span>
              ${s.confronted ? `<span class="meta-stamp meta-stamp--wine">Confronted</span>` : ""}
            </div>
          </div>
          <p class="nb-quote">&ldquo;${escapeHtml(stripOuterQuotes(s.statement))}&rdquo;</p>
          ${
            s.interviewed && s.alibi_summary
              ? `<div class="nb-alibi-line"><strong>Stated Alibi:</strong> ${escapeHtml(s.alibi_summary)}</div>`
              : `<div class="nb-alibi-line is-muted">Question ${escapeHtml(s.name)} directly to record their detailed alibi.</div>`
          }
          ${
            notesForSuspect.length
              ? `<ul class="nb-subnotes">
                   ${notesForSuspect.map((n) => `<li>${escapeHtml(n.note)}</li>`).join("")}
                 </ul>`
              : ""
          }
        </article>`;
    })
    .join("");

  return `<div class="nb-stack-list">${cards}</div>`;
}

function renderFindingsTab() {
  const recorded = appState.contradictionsData?.recorded_statements || [];
  if (!recorded.length) {
    return `
      <div class="nb-empty">
        No interview findings logged yet. Question suspects in the Interrogation Chamber to uncover key statements and details.
      </div>`;
  }

  return `
    <div class="nb-stack-list">
      ${recorded
        .map(
          (item) => `
          <div class="nb-finding-row ${item.is_confrontation_node ? "is-confrontation" : ""}">
            <div class="nb-finding-head">
              <strong>${escapeHtml(suspectName(item.suspect_id))}</strong>
              <span class="meta-stamp ${item.is_confrontation_node ? "meta-stamp--wine" : ""}">
                ${item.is_confrontation_node ? "Post-Confrontation Statement" : "Interview Note"}
              </span>
            </div>
            <p class="nb-finding-note">${escapeHtml(item.note)}</p>
          </div>`
        )
        .join("")}
    </div>`;
}

function renderContradictionsTab() {
  const data = appState.contradictionsData || {};
  const confirmed = data.confirmed || [];

  if (!confirmed.length) {
    return `
      <div class="nb-empty">
        No contradictions confirmed yet (${data.confirmed_count || 0} / ${data.total_count || 4}). Present contradicting evidence while questioning suspects to expose false claims.
      </div>`;
  }

  return `
    <div class="nb-stack-list">
      ${confirmed
        .map(
          (c) => `
          <article class="nb-contradiction-card">
            <div class="nb-finding-head">
              <span class="contradiction-tag">${escapeHtml(c.id)} &middot; ${escapeHtml(suspectName(c.suspect_id))}</span>
              <span class="ev-id-pill">${escapeHtml(c.evidence_id)}</span>
            </div>
            <div class="nb-contra-col">
              <div><strong>Suspect Claim:</strong> ${escapeHtml(c.claim_summary)}</div>
              <div><strong>Confirmed Reality:</strong> ${escapeHtml(c.finding_text)}</div>
            </div>
          </article>`
        )
        .join("")}
    </div>`;
}

function renderHypothesesTab() {
  const hypotheses = appState.hypotheses || [];
  return `
    <div class="nb-stack-list">
      <div class="nb-hyp-banner">
        <div>
          <strong>Working Hypotheses Ledger</strong>
          <p class="setting-desc" style="margin:4px 0 0;">
            Track speculative links between collected records and suspects. Working hypotheses appear as dashed amber threads on the Evidence Board and never influence official deductions or the verdict.
          </p>
        </div>
        <button type="button" class="btn btn-secondary btn-compact" id="btn-nb-goto-board">View on Evidence Board</button>
      </div>
      ${buildHypothesisFormHtml("nb-hyp")}
      <div id="nb-hyp-feedback" class="present-feedback" hidden></div>
      <div class="nb-stack-list">
        ${buildHypothesesCardsHtml(hypotheses, { showFocusButton: true })}
      </div>
    </div>`;
}

function renderObjectivesTab() {
  const gs = appState.gameState;
  const c = gs?.counts || {};
  const archiveLoc = (appState.locations || []).find((l) => l.id === "L02");
  const drawerDone = (archiveLoc?.actions || []).some((a) => a.id === "ACT_ARCHIVE_DRAWER" && a.completed);
  const validatedCount = (appState.connectionsData?.validated_links || []).length;
  const misleadingExplained = (appState.connectionsData?.explained_misleading || []).length > 0;

  const mandatory = [
    {
      done: (c.evidence_discovered || 0) >= 6,
      title: `Gather Core Case Records (${c.evidence_discovered || 0} / ${c.playable_evidence_total || 9} collected)`,
      desc: "Inspect Academy scenes to build a complete chain of entry, metal attunement, and voice-seal records.",
    },
    {
      done: validatedCount >= 3,
      title: `Establish Validated Proof Links (${validatedCount} validated)`,
      desc: "Connect matching evidence pairs on the Evidence Board to narrow down who meets every physical condition.",
    },
    {
      done: Boolean(gs?.solved),
      title: "Submit & Confirm Final Accusation",
      desc: "Name the culprit, physical method, and validated proof chain in the Final Accusation report.",
    },
  ];

  const optional = [
    {
      done: drawerDone,
      title: "Inspect Secondary Registrar Drawer (Optional Backup Path)",
      desc: "Unlocking the hidden Archive drawer reveals an alternative certificate verifying vocal seals.",
    },
    {
      done: misleadingExplained,
      title: "Account for Misleading Evidence",
      desc: "Connect conflicting records to explain away false leads without leaving an unaddressed anomaly.",
    },
    {
      done: (c.suspects_interviewed || 0) >= (c.total_suspects || 4),
      title: `Interview All Four Suspects (${c.suspects_interviewed || 0} / ${c.total_suspects || 4})`,
      desc: "Optional for final verdict if physical proof is complete, but illuminates motives and alibis.",
    },
    {
      done: (c.contradictions_identified || 0) >= (c.total_contradictions || 4),
      title: `Uncover All Contradictions (${c.contradictions_identified || 0} / ${c.total_contradictions || 4})`,
      desc: "Optional thoroughness goal that exposes personal lies across all four suspects.",
    },
  ];

  const renderGroup = (heading, badge, list) => `
    <div class="nb-obj-group">
      <div class="nb-obj-group-head">
        <h3 class="nb-ev-title">${escapeHtml(heading)}</h3>
        <span class="meta-stamp">${escapeHtml(badge)}</span>
      </div>
      <div class="nb-objectives-list">
        ${list
          .map(
            (it) => `
            <div class="nb-obj-row ${it.done ? "is-done" : ""}">
              <div class="nb-obj-check">${it.done ? "&#10003;" : ""}</div>
              <div>
                <div class="nb-obj-title">${escapeHtml(it.title)}</div>
                <div class="nb-obj-desc">${escapeHtml(it.desc)}</div>
              </div>
            </div>`
          )
          .join("")}
      </div>
    </div>`;

  return `
    <div class="nb-stack-list">
      ${renderGroup("Required to Close the Case", "Mandatory Proof", mandatory)}
      ${renderGroup("Thoroughness & Optional Leads", "Optional", optional)}
    </div>`;
}

export function renderNotebookView(refreshDataFn) {
  const container = document.getElementById("view-notebook-root");
  if (!container) {
    return;
  }

  const activeTab = appState.notebookTab || "evidence";
  const tabBtnsHtml = TABS.map((t) => {
    let countTag = "";
    if (t.id === "evidence") {
      countTag = `(${(appState.collectedEvidence || []).length})`;
    } else if (t.id === "contradictions") {
      countTag = `(${appState.contradictionsData?.confirmed_count || 0}/${appState.contradictionsData?.total_count || 4})`;
    } else if (t.id === "findings") {
      countTag = `(${(appState.contradictionsData?.recorded_statements || []).length})`;
    } else if (t.id === "hypotheses") {
      countTag = `(${(appState.hypotheses || []).length})`;
    }
    return `
      <button type="button"
              class="nb-tab-btn ${activeTab === t.id ? "is-active" : ""}"
              role="tab"
              aria-selected="${activeTab === t.id ? "true" : "false"}"
              data-nb-tab="${t.id}">
        ${escapeHtml(t.label)} <span class="nb-tab-count">${escapeHtml(countTag)}</span>
      </button>`;
  }).join("");

  let bodyHtml = "";
  if (activeTab === "evidence") {
    bodyHtml = renderEvidenceTab();
  } else if (activeTab === "statements") {
    bodyHtml = renderStatementsTab();
  } else if (activeTab === "findings") {
    bodyHtml = renderFindingsTab();
  } else if (activeTab === "contradictions") {
    bodyHtml = renderContradictionsTab();
  } else if (activeTab === "hypotheses") {
    bodyHtml = renderHypothesesTab();
  } else {
    bodyHtml = renderObjectivesTab();
  }

  container.innerHTML = `
    <div class="shell-heading-row">
      <div>
        <div class="shell-kicker">Detective Journal</div>
        <h1 class="shell-title">Case Notebook</h1>
        <p class="shell-subtitle">
          A bound record of verified evidence, recorded testimony, working theories, and exposed contradictions.
        </p>
      </div>
      <button type="button" class="btn btn-ghost" id="btn-nb-back-overview">Back to Overview</button>
    </div>

    <div class="nb-journal-book">
      <div class="nb-tabs-row" role="tablist" aria-label="Notebook Sections">
        ${tabBtnsHtml}
      </div>
      <div class="nb-page-body">
        ${bodyHtml}
      </div>
    </div>`;

  document.getElementById("btn-nb-back-overview")?.addEventListener("click", () => {
    showShellView("overview");
  });

  container.querySelectorAll("[data-nb-tab]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.notebookTab = btn.dataset.nbTab;
      renderNotebookView(refreshDataFn);
    });
  });

  const searchInput = document.getElementById("nb-search-input");
  if (searchInput) {
    searchInput.addEventListener("input", (ev) => {
      const pos = ev.target.selectionStart;
      appState.notebookSearch = ev.target.value;
      renderNotebookView(refreshDataFn);
      const nextInput = document.getElementById("nb-search-input");
      if (nextInput) {
        nextInput.focus();
        nextInput.setSelectionRange(pos, pos);
      }
    });
  }

  document.getElementById("nb-loc-select")?.addEventListener("change", (ev) => {
    appState.notebookLocationFilter = ev.target.value;
    renderNotebookView(refreshDataFn);
  });

  document.getElementById("nb-type-select")?.addEventListener("change", (ev) => {
    appState.notebookTypeFilter = ev.target.value;
    renderNotebookView(refreshDataFn);
  });

  container.querySelectorAll("[data-nb-open-ev]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const evId = btn.dataset.nbOpenEv;
      const found = (appState.collectedEvidence || []).find((e) => e.id === evId);
      if (found) {
        openCollectedEvidenceModal(found);
      }
    });
  });

  document.getElementById("btn-nb-goto-board")?.addEventListener("click", () => {
    showShellView("board");
  });

  const hypFeedback = (msg) => {
    const el = document.getElementById("nb-hyp-feedback");
    if (el && msg) {
      el.textContent = msg;
      el.hidden = false;
    }
  };
  bindHypothesisForm("nb-hyp", refreshDataFn, hypFeedback);

  container.querySelectorAll("[data-hyp-remove]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      await deleteHypothesis(btn.dataset.hypRemove, refreshDataFn, hypFeedback);
    });
  });

  container.querySelectorAll("[data-hyp-focus]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.boardSelectedElement = { kind: "edge", id: `hyp-${btn.dataset.hypFocus}` };
      showShellView("board");
    });
  });
}
