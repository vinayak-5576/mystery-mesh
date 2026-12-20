/* Interactive Location Exploration screen with illustration-aligned hotspots. */
import { api } from "./api.js?v=5d";
import { appState } from "./state.js?v=5d";
import { playDiscoveryTone } from "./audio.js?v=5d";
import { inspectAndOpenEvidence } from "./evidence.js?v=5d";
import { showShellView } from "./navigation.js?v=5d";
import { escapeHtml, getLocationAsset, getEvidenceMeta } from "./utils.js?v=5d";

/* Hotspot percentages calibrated directly to the generated 16:9 illustrations. */
const HOTSPOT_COORDS = {
  L01: {
    C01: { x: 11.5, y: 50.5 },
    C03: { x: 57.5, y: 53.0 },
    C05: { x: 73.5, y: 56.5 },
    C08: { x: 87.5, y: 73.5 },
  },
  L02: {
    C02: { x: 28.5, y: 76.5 },
    C04: { x: 44.5, y: 49.0 },
    C07: { x: 83.5, y: 78.5 },
    ACT_ARCHIVE_DRAWER: { x: 83.5, y: 78.5 },
  },
  L03: {
    C06: { x: 21.5, y: 56.5 },
    C09: { x: 82.0, y: 55.0 },
  },
};

function buildLocationHotspots(loc) {
  const coords = HOTSPOT_COORDS[loc.id] || {};
  const list = [];

  (loc.evidence || []).forEach((ev) => {
    const pos = coords[ev.id];
    if (!pos) {
      return;
    }
    const meta = getEvidenceMeta(ev.id);
    list.push({
      kind: "evidence",
      id: ev.id,
      title: ev.title,
      collected: Boolean(ev.collected),
      subtitle: meta.typeLabel,
      x: pos.x,
      y: pos.y,
    });
  });

  (loc.actions || []).forEach((act) => {
    if (!act.completed && coords[act.id]) {
      const pos = coords[act.id];
      list.push({
        kind: "action",
        id: act.id,
        title: "Secondary Registrar Drawer",
        collected: false,
        subtitle: act.label,
        x: pos.x,
        y: pos.y,
      });
    }
  });

  return list;
}

export function renderLocationsView(refreshDataFn) {
  const container = document.getElementById("view-locations-root");
  if (!container) {
    return;
  }

  const locations = appState.locations || [];
  if (!locations.length) {
    container.innerHTML = `<div class="shell-panel"><p class="setting-desc">No locations available for the active case.</p></div>`;
    return;
  }

  const currentLoc = locations.find((l) => l.id === appState.selectedLocationId) || locations[0];
  appState.selectedLocationId = currentLoc.id;
  const asset = getLocationAsset(currentLoc.id);
  const hotspots = buildLocationHotspots(currentLoc);

  const collectedCount = (currentLoc.evidence || []).filter((e) => e.collected).length;
  const totalAccessible = (currentLoc.evidence || []).length;
  const pendingAction = (currentLoc.actions || []).find((a) => !a.completed);

  const tabsHtml = locations
    .map((loc) => {
      const done = (loc.evidence || []).filter((e) => e.collected).length;
      const tot = (loc.evidence || []).length;
      const isSelected = loc.id === currentLoc.id;
      return `
        <button type="button"
                class="loc-tab-btn ${isSelected ? "is-active" : ""}"
                data-select-loc="${escapeHtml(loc.id)}">
          <span class="loc-tab-name">${escapeHtml(loc.name)}</span>
          <span class="loc-tab-count">${done}/${tot}</span>
        </button>`;
    })
    .join("");

  const noticeHtml = appState.locationNotice
    ? `
      <div class="loc-notice loc-notice--${escapeHtml(appState.locationNotice.type || "info")}" role="status">
        <span>${escapeHtml(appState.locationNotice.text)}</span>
        <button type="button" class="btn-link-muted" id="btn-dismiss-loc-notice">Dismiss</button>
      </div>`
    : "";

  const hotspotsHtml = hotspots
    .map((hs, idx) => {
      const stateClass = hs.kind === "action"
        ? "is-action"
        : (hs.collected ? "is-collected" : "is-uninspected");
      return `
        <button type="button"
                class="scene-hotspot ${stateClass} ${appState.hotspotsVisible ? "" : "is-subtle"}"
                style="left:${hs.x}%;top:${hs.y}%;"
                data-hotspot-kind="${escapeHtml(hs.kind)}"
                data-hotspot-id="${escapeHtml(hs.id)}"
                aria-label="${escapeHtml(hs.title)} — ${escapeHtml(hs.collected ? "Collected" : hs.subtitle)}">
          <span class="hotspot-beacon"></span>
          <span class="hotspot-tag">${hs.kind === "action" ? "Search" : escapeHtml(hs.id)}</span>
          <span class="hotspot-tooltip">${escapeHtml(hs.title)} (${hs.kind === "action" ? "Action" : hs.collected ? "Collected" : "Inspect"})</span>
        </button>`;
    })
    .join("");

  const railHtml = hotspots
    .map((hs) => {
      const statusLabel =
        hs.kind === "action"
          ? "Searchable Fixture"
          : hs.collected
            ? "Collected"
            : "Uninspected";
      const badgeClass =
        hs.kind === "action"
          ? "meta-stamp--wine"
          : hs.collected
            ? "meta-stamp--emerald"
            : "";
      return `
        <button type="button"
                class="loc-object-btn ${hs.collected ? "is-collected" : ""}"
                data-hotspot-kind="${escapeHtml(hs.kind)}"
                data-hotspot-id="${escapeHtml(hs.id)}">
          <div class="loc-object-top">
            <span class="loc-object-code">${hs.kind === "action" ? "FIXTURE" : escapeHtml(hs.id)}</span>
            <span class="meta-stamp ${badgeClass}">${escapeHtml(statusLabel)}</span>
          </div>
          <div class="loc-object-title">${escapeHtml(hs.title)}</div>
          <div class="loc-object-sub">${escapeHtml(hs.subtitle)}</div>
        </button>`;
    })
    .join("");

  container.innerHTML = `
    <div class="shell-heading-row">
      <div>
        <div class="shell-kicker">Scene Examination &middot; ${escapeHtml(currentLoc.name)}</div>
        <h1 class="shell-title">${escapeHtml(currentLoc.name)}</h1>
        <p class="shell-subtitle">${escapeHtml(currentLoc.description)}</p>
      </div>
      <div class="loc-header-controls">
        <button type="button" class="btn btn-secondary" id="btn-toggle-hotspots">
          ${appState.hotspotsVisible ? "Hide Markers" : "Show Markers"}
        </button>
        <button type="button" class="btn btn-ghost" id="btn-loc-back-overview">Back to Overview</button>
      </div>
    </div>

    <div class="loc-tabs-bar" role="tablist" aria-label="Academy Locations">
      ${tabsHtml}
      <div class="loc-progress-summary">
        Accessible Records: <strong>${collectedCount} / ${totalAccessible}</strong>
        ${pendingAction ? " &middot; Unsearched fixture present" : ""}
      </div>
    </div>

    ${noticeHtml}

    <div class="loc-workspace-grid">
      <div class="loc-scene-frame">
        <div class="loc-scene-viewport">
          <img class="loc-scene-img"
               src="${escapeHtml(asset.image)}"
               alt="Atmospheric illustration of ${escapeHtml(currentLoc.name)}" />
          <div class="loc-scene-vignette" aria-hidden="true"></div>
          <div class="loc-hotspot-layer">
            ${hotspotsHtml}
          </div>
        </div>
        <div class="loc-scene-caption">
          <span>${escapeHtml(asset.subtitle)}</span>
          <span>Click highlighted scene objects or use the object index.</span>
        </div>
      </div>

      <aside class="loc-object-rail" aria-label="Accessible Objects in ${escapeHtml(currentLoc.name)}">
        <div class="loc-rail-header">
          <h2 class="shell-panel-title" style="margin:0;">Inspectable Objects</h2>
          <span class="loc-rail-count">${hotspots.length} items</span>
        </div>
        <div class="loc-object-list">
          ${railHtml}
        </div>
      </aside>
    </div>`;

  // Bind location switcher
  container.querySelectorAll("[data-select-loc]").forEach((btn) => {
    btn.addEventListener("click", () => {
      appState.selectedLocationId = btn.dataset.selectLoc;
      appState.locationNotice = null;
      showShellView("locations", true, btn.dataset.selectLoc);
      renderLocationsView(refreshDataFn);
    });
  });

  document.getElementById("btn-toggle-hotspots")?.addEventListener("click", () => {
    appState.hotspotsVisible = !appState.hotspotsVisible;
    renderLocationsView(refreshDataFn);
  });

  document.getElementById("btn-loc-back-overview")?.addEventListener("click", () => {
    showShellView("overview");
  });

  document.getElementById("btn-dismiss-loc-notice")?.addEventListener("click", () => {
    appState.locationNotice = null;
    renderLocationsView(refreshDataFn);
  });

  // Bind both image hotspots & keyboard rail objects through one handler
  container.querySelectorAll("[data-hotspot-kind]").forEach((el) => {
    el.addEventListener("click", async () => {
      const kind = el.dataset.hotspotKind;
      const id = el.dataset.hotspotId;

      if (kind === "evidence") {
        await inspectAndOpenEvidence(id, refreshDataFn);
      } else if (kind === "action") {
        if (appState.busy) {
          return;
        }
        appState.busy = true;
        try {
          const res = await api.performAction(id);
          playDiscoveryTone();
          const unlockedNames = (res.unlocked_evidence || [])
            .map((e) => `${e.id}: ${e.title}`)
            .join(", ");
          appState.locationNotice = {
            type: "success",
            text: unlockedNames
              ? `${res.message} Unlocked for inspection: ${unlockedNames}.`
              : res.message,
          };
          await refreshDataFn();
        } catch (err) {
          appState.locationNotice = { type: "error", text: err.message };
          renderLocationsView(refreshDataFn);
        } finally {
          appState.busy = false;
        }
      }
    });
  });
}
