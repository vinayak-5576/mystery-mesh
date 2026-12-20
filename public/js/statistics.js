/* Official Performance Report & Score Breakdown Renderer (from C GET /api/statistics & /api/resolution). */
import { escapeHtml } from "./utils.js?v=5d";

export function formatDurationSeconds(totalSec) {
  const sec = Math.max(0, Math.round(Number(totalSec || 0)));
  const mins = Math.floor(sec / 60);
  const rem = sec % 60;
  if (mins <= 0) {
    return `${rem}s`;
  }
  return `${mins}m ${String(rem).padStart(2, "0")}s`;
}

export function buildPerformanceReportHtml(statsData) {
  if (!statsData) {
    return "";
  }
  const rep = statsData.report || {};
  const metrics = [
    { label: "Investigation Duration", value: formatDurationSeconds(statsData.duration_seconds) },
    {
      label: "Evidence Collected",
      value: `${statsData.evidence_discovered ?? 0} / ${statsData.playable_evidence_total ?? 9}`,
    },
    {
      label: "Suspects Interviewed",
      value: `${statsData.suspects_interviewed ?? 0} / ${statsData.total_suspects ?? 4}`,
    },
    { label: "Questions Asked", value: String(statsData.questions_asked ?? 0) },
    {
      label: "Contradictions Discovered",
      value: `${statsData.contradictions_identified ?? 0} / ${statsData.total_contradictions ?? 4}`,
    },
    { label: "Verified Connections", value: String(statsData.valid_connections ?? 0) },
    { label: "Incorrect Connections", value: String(statsData.incorrect_connection_attempts ?? 0) },
    { label: "Hypotheses Created", value: String(statsData.hypotheses_created ?? 0) },
    { label: "Accusation Attempts", value: String(statsData.accusation_attempts ?? 0) },
    { label: "Hints Used", value: String(statsData.hints_used ?? 0) },
    {
      label: "Misleading Lead Explained",
      value: statsData.red_herring_explained ? "Yes" : "No",
    },
  ];

  const breakdownRows = [
    { label: "Base Case Closure", val: `+${rep.base_score ?? 0}` },
    { label: "Evidence Collection", val: `+${rep.evidence_score ?? 0}` },
    { label: "Contradictions Exposed", val: `+${rep.contradiction_score ?? 0}` },
    { label: "Suspect Interrogation", val: `+${rep.interview_score ?? 0}` },
    { label: "Misleading Lead Accounted", val: `+${rep.red_herring_score ?? 0}` },
    { label: "Deduction Precision", val: `+${rep.precision_score ?? 0}` },
    { label: "Penalties (Hints / Errors / Wrong Accusations)", val: `-${rep.penalty_points ?? 0}`, isPenalty: true },
  ];

  return `
    <section class="perf-dossier" aria-label="Investigation Performance Report">
      <div class="perf-header-row">
        <div>
          <div class="shell-kicker">Official Closing Assessment</div>
          <h2 class="perf-title">Investigation Performance Report</h2>
        </div>
        <div class="perf-rank-seal">
          <div class="perf-rank-kicker">Detective Rank</div>
          <div class="perf-rank-name">${escapeHtml(rep.rank_title || "Investigator")}</div>
          <div class="perf-rank-score">${escapeHtml(String(rep.total_score ?? 0))} pts</div>
        </div>
      </div>

      <div class="perf-metrics-grid">
        ${metrics
          .map(
            (m) => `
            <div class="perf-metric-cell">
              <div class="perf-metric-label">${escapeHtml(m.label)}</div>
              <div class="perf-metric-val">${escapeHtml(m.value)}</div>
            </div>`
          )
          .join("")}
      </div>

      <div class="perf-score-table">
        <div class="perf-subhead">Transparent Score Breakdown</div>
        ${breakdownRows
          .map(
            (row) => `
            <div class="perf-score-row ${row.isPenalty ? "is-penalty" : ""}">
              <span>${escapeHtml(row.label)}</span>
              <strong>${escapeHtml(row.val)}</strong>
            </div>`
          )
          .join("")}
        <div class="perf-score-row is-total">
          <span>Final Investigation Score</span>
          <strong>${escapeHtml(String(rep.total_score ?? 0))}</strong>
        </div>
      </div>
    </section>`;
}
