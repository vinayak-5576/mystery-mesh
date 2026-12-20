/* Lightweight frontend UI state store (no duplicated game rules). */
const SETTINGS_KEY = "mysterymesh_ui_settings_v1";

function loadSettings() {
  try {
    const raw = localStorage.getItem(SETTINGS_KEY);
    if (raw) {
      const parsed = JSON.parse(raw);
      return {
        soundEnabled: parsed.soundEnabled !== false,
        reducedMotion: Boolean(parsed.reducedMotion),
      };
    }
  } catch (_) {
    /* Ignore localStorage restrictions */
  }
  return {
    soundEnabled: true,
    reducedMotion: window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches,
  };
}

export const appState = {
  activeScreen: "landing",
  activeShellView: "overview",
  backendOnline: false,
  backendError: null,
  cases: [],
  gameState: null,
  locations: [],
  suspects: [],
  collectedEvidence: [],
  contradictionsData: {
    confirmed_count: 0,
    total_count: 4,
    confirmed: [],
    recorded_statements: [],
  },
  connectionsData: {
    validated_links: [],
    explained_misleading: [],
  },
  hypotheses: [],
  graphData: {
    visible_vertex_count: 0,
    edge_count: 0,
    nodes: [],
    edges: [],
  },
  resolutionData: null,
  resolutionAnimatePending: false,
  resolutionRevealed: false,

  selectedLocationId: "L01",
  hotspotsVisible: true,
  locationNotice: null,
  selectedSuspectId: "S01",
  currentDialogueNode: null,
  interrogationHistory: [],
  presentFeedback: null,
  recentContradiction: null,

  /* Evidence Board state (Inspector collapsed by default until selection) */
  boardConnectMode: false,
  boardFirstNodeId: null,
  boardSecondNodeId: null,
  boardShowRelationModal: false,
  boardSelectedElement: null,
  boardHighlightNeighbors: false,
  boardSearch: "",
  boardCategoryFilter: "all",
  boardTrayCollapsed: false,
  boardInspectorCollapsed: true,
  boardSidebarCollapsed: false,
  boardSidebarUserToggled: false,
  boardFullscreen: false,
  boardNotice: null,
  boardLayers: {
    validated: true,
    derived: true,
    hypotheses: true,
    contradictions: true,
    misleading: true,
  },

  hypothesisFormOpen: false,

  accusationStage: 1,
  accusationSuspectId: null,
  accusationMethodId: null,
  accusationCitedLinks: [],
  accusationFeedback: null,

  notebookTab: "evidence",
  notebookSearch: "",
  notebookLocationFilter: "all",
  notebookTypeFilter: "all",
  activeModalEvidence: null,

  /* DSA Lab & What-if Analysis UI state */
  dsaActiveModule: "graph",
  dsaWarningAccepted: false,
  dsaPresentationMode: false,
  dsaDemoActive: false,
  dsaDemoIndex: 0,
  dsaData: {
    bfs: null,
    bfsSource: "C03",
    bfsDest: "S02",
    dfs: null,
    dfsStart: "INCIDENT",
    components: null,
    hash: null,
    hashQuery: "",
    stack: null,
    expr: null,
    exprMode: "eval",
    candidates: null,
    adjacency: null,
    adjSelectedId: "INCIDENT",
    whatif: null,
  },

  busy: false,
  settings: loadSettings(),
};

export function saveSettings() {
  try {
    localStorage.setItem(SETTINGS_KEY, JSON.stringify(appState.settings));
  } catch (_) {
    /* Ignore storage quota/privacy errors */
  }
}

export function hasActiveProgress(gs = appState.gameState) {
  if (!gs || !gs.counts) {
    return false;
  }
  const c = gs.counts;
  return Boolean(
    gs.solved ||
      c.evidence_discovered > 0 ||
      c.actions_completed > 0 ||
      c.connections > 0 ||
      c.suspects_interviewed > 0 ||
      c.contradictions_identified > 0 ||
      c.hypotheses > 0
  );
}

export function resetTransientUiState() {
  appState.selectedLocationId = "L01";
  appState.locationNotice = null;
  appState.selectedSuspectId = "S01";
  appState.currentDialogueNode = null;
  appState.interrogationHistory = [];
  appState.presentFeedback = null;
  appState.recentContradiction = null;

  appState.boardConnectMode = false;
  appState.boardFirstNodeId = null;
  appState.boardSecondNodeId = null;
  appState.boardShowRelationModal = false;
  appState.boardSelectedElement = null;
  appState.boardHighlightNeighbors = false;
  appState.boardInspectorCollapsed = true;
  appState.boardSearch = "";
  appState.boardCategoryFilter = "all";
  appState.boardNotice = null;
  appState.hypothesisFormOpen = false;

  appState.accusationStage = 1;
  appState.accusationSuspectId = null;
  appState.accusationMethodId = null;
  appState.accusationCitedLinks = [];
  appState.accusationFeedback = null;

  appState.resolutionData = null;
  appState.resolutionAnimatePending = false;
  appState.resolutionRevealed = false;

  appState.dsaData.bfs = null;
  appState.dsaData.dfs = null;
  appState.dsaData.components = null;
  appState.dsaData.hash = null;
  appState.dsaData.stack = null;
  appState.dsaData.expr = null;
  appState.dsaData.candidates = null;
  appState.dsaData.adjacency = null;
  appState.dsaData.whatif = null;
  appState.dsaDemoActive = false;

  appState.activeModalEvidence = null;
  appState.notebookSearch = "";
  appState.notebookLocationFilter = "all";
  appState.notebookTypeFilter = "all";
}
