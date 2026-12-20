/* Screen & workspace subview navigation + modal management. */
import { appState } from "./state.js?v=5d";

const SCREEN_HASH = {
  landing: "#landing",
  archive: "#archive",
  briefing: "#briefing",
  shell: "#investigation",
};

const SHELL_VIEW_HASH = {
  overview: "#investigation",
  locations: "#locations",
  suspects: "#suspects",
  interrogation: "#interrogation",
  board: "#board",
  notebook: "#notebook",
  accusation: "#accusation",
  resolution: "#resolution",
  dsa: "#dsa-lab",
};

export function parseRouteFromHash() {
  const raw = window.location.hash || "";
  const [routePart, paramPart] = raw.split(":");

  if (routePart === "#whatif") {
    return { screen: "shell", shellView: "dsa", param: "whatif" };
  }

  for (const [viewName, hash] of Object.entries(SHELL_VIEW_HASH)) {
    if (routePart === hash) {
      return { screen: "shell", shellView: viewName, param: paramPart || null };
    }
  }
  for (const [screenName, hash] of Object.entries(SCREEN_HASH)) {
    if (routePart === hash) {
      return { screen: screenName, shellView: appState.activeShellView || "overview", param: paramPart || null };
    }
  }
  return { screen: "landing", shellView: "overview", param: null };
}

export function showScreen(screenName, updateHash = true) {
  const screens = document.querySelectorAll(".screen");
  screens.forEach((el) => {
    const match = el.dataset.screen === screenName;
    el.classList.toggle("is-active", match);
    el.setAttribute("aria-hidden", match ? "false" : "true");
  });

  appState.activeScreen = screenName;
  if (updateHash) {
    let targetHash = SCREEN_HASH[screenName] || "#landing";
    if (screenName === "shell") {
      targetHash = SHELL_VIEW_HASH[appState.activeShellView] || "#investigation";
    }
    if (window.location.hash !== targetHash) {
      window.location.hash = targetHash;
    }
  }
  window.scrollTo({ top: 0, behavior: "auto" });
}

export function showShellView(viewName, updateHash = true, param = null) {
  let validView = SHELL_VIEW_HASH[viewName] ? viewName : "overview";
  if (validView === "accusation" && appState.gameState?.solved) {
    validView = "resolution";
  }
  if (validView === "resolution" && !appState.gameState?.solved) {
    validView = "accusation";
  }

  appState.activeShellView = validView;

  if (validView === "locations" && param) {
    appState.selectedLocationId = param;
  } else if (validView === "interrogation" && param) {
    appState.selectedSuspectId = param;
  } else if (validView === "dsa" && param) {
    appState.dsaActiveModule = param;
  }

  document.querySelectorAll(".shell-view").forEach((panel) => {
    const match = panel.dataset.shellView === validView;
    panel.hidden = !match;
    panel.classList.toggle("is-active", match);
  });

  document.querySelectorAll(".shell-nav-item[data-shell-view]").forEach((btn) => {
    const btnView = btn.dataset.shellView;
    const isActive =
      btnView === validView ||
      (validView === "interrogation" && btnView === "suspects") ||
      (validView === "resolution" && btnView === "accusation");
    btn.classList.toggle("is-active", isActive);
  });

  if (validView !== "board" && validView !== "dsa") {
    document.querySelector(".shell-sidebar")?.classList.remove("is-collapsed-by-board");
  }

  if (appState.activeScreen !== "shell") {
    showScreen("shell", false);
  }

  if (updateHash) {
    const base = SHELL_VIEW_HASH[validView];
    const targetHash = param ? `${base}:${param}` : base;
    if (window.location.hash !== targetHash) {
      window.location.hash = targetHash;
    }
  }
  window.scrollTo({ top: 0, behavior: "auto" });
}

export function screenFromHash() {
  return parseRouteFromHash().screen;
}

export function openModal(modalId) {
  const el = document.getElementById(modalId);
  if (el) {
    el.classList.add("is-open");
    el.setAttribute("aria-hidden", "false");
  }
}

export function closeModal(modalId) {
  const el = document.getElementById(modalId);
  if (el) {
    el.classList.remove("is-open");
    el.setAttribute("aria-hidden", "true");
  }
}
