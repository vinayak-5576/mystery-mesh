/* Same-origin API client for the MysteryMesh C HTTP backend. */
export class ApiError extends Error {
  constructor(status, code, message) {
    super(message);
    this.status = status;
    this.code = code || "API_ERROR";
  }
}

let wasmCallPromise = null;

function isLocalCivetWeb() {
  const h = window.location.hostname;
  return h === "127.0.0.1" || h === "localhost";
}

function loadWasmEngine() {
  if (!wasmCallPromise) {
    wasmCallPromise = new Promise((resolve, reject) => {
      const s = document.createElement("script");
      s.src = "/wasm/mysterymesh.js?v=5d2";
      s.async = true;
      s.onload = () => {
        if (typeof window.createMysteryMeshModule === "function") {
          window
            .createMysteryMeshModule({
              locateFile: (file) => `/wasm/${file}`,
            })
            .then((Mod) => {
              const fn = Mod.cwrap("mm_wasm_call", "string", ["string", "string", "string"]);
              resolve(fn);
            })
            .catch(reject);
        } else {
          reject(new Error("WebAssembly engine initializer missing."));
        }
      };
      s.onerror = () => reject(new Error("Failed to load MysteryMesh WebAssembly engine."));
      document.head.appendChild(s);
    });
  }
  return wasmCallPromise;
}

async function request(method, path, body = null) {
  if (!isLocalCivetWeb()) {
    const wasmCall = await loadWasmEngine();
    const raw = wasmCall(method, path, body !== null ? JSON.stringify(body) : "");
    const envelope = JSON.parse(raw);
    const status = envelope.status || 500;
    const payload = envelope.body;
    if (status < 200 || status >= 300 || !payload?.ok) {
      const code = payload?.error?.code || `HTTP_${status}`;
      const msg = payload?.error?.message || `Request failed with HTTP ${status}.`;
      throw new ApiError(status, code, msg);
    }
    return payload.data;
  }

  const options = {
    method,
    headers: {},
    cache: "no-store",
  };
  if (body !== null) {
    options.headers["Content-Type"] = "application/json";
    options.body = JSON.stringify(body);
  }

  let response;
  try {
    response = await fetch(path, options);
  } catch (networkErr) {
    throw new ApiError(
      0,
      "BACKEND_UNREACHABLE",
      "Unable to reach the local MysteryMesh server (http://127.0.0.1:8080)."
    );
  }

  let payload;
  try {
    payload = await response.json();
  } catch (parseErr) {
    throw new ApiError(
      response.status,
      "INVALID_RESPONSE",
      `Server returned non-JSON response (HTTP ${response.status}).`
    );
  }

  if (!response.ok || !payload.ok) {
    const code = payload?.error?.code || `HTTP_${response.status}`;
    const msg = payload?.error?.message || `Request failed with HTTP ${response.status}.`;
    throw new ApiError(response.status, code, msg);
  }

  return payload.data;
}

export const api = {
  getHealth: () => request("GET", "/api/health"),
  getCases: () => request("GET", "/api/cases"),
  startCase: (caseId) => request("POST", "/api/case/start", caseId ? { case_id: caseId } : {}),
  getState: () => request("GET", "/api/state"),
  resetInvestigation: () => request("POST", "/api/reset", {}),
  setMode: (mode) => request("POST", "/api/mode", { mode }),

  getLocations: () => request("GET", "/api/locations"),
  performAction: (actionId) => request("POST", "/api/location/action", { action_id: actionId }),
  inspectEvidence: (evidenceId) => request("POST", "/api/evidence/inspect", { evidence_id: evidenceId }),
  getCollectedEvidence: () => request("GET", "/api/evidence/collected"),

  getSuspects: () => request("GET", "/api/suspects"),
  startInterrogation: (suspectId) => request("POST", "/api/interrogation/start", { suspect_id: suspectId }),
  chooseDialogue: (nodeId, choiceIndex) =>
    request("POST", "/api/interrogation/choose", { node_id: nodeId, choice_index: choiceIndex }),
  presentEvidence: (suspectId, nodeId, evidenceId) =>
    request("POST", "/api/interrogation/present", {
      suspect_id: suspectId,
      node_id: nodeId,
      evidence_id: evidenceId,
    }),
  getContradictions: () => request("GET", "/api/contradictions"),

  getGraph: () => request("GET", "/api/graph"),
  getConnections: () => request("GET", "/api/connections"),
  createConnection: (evidenceAId, evidenceBId, relation) =>
    request("POST", "/api/connection/create", {
      evidence_a_id: evidenceAId,
      evidence_b_id: evidenceBId,
      relation,
    }),
  undoConnection: () => request("POST", "/api/undo", {}),

  getHypotheses: () => request("GET", "/api/hypotheses"),
  createHypothesis: (evidenceId, suspectId, note) =>
    request("POST", "/api/hypothesis/create", {
      evidence_id: evidenceId,
      suspect_id: suspectId,
      note: note || "",
    }),
  removeHypothesis: (hypothesisId) =>
    request("POST", "/api/hypothesis/remove", { hypothesis_id: hypothesisId }),

  requestHint: () => request("POST", "/api/hint", {}),
  accuse: (suspectId, methodId, citedLinkIds) =>
    request("POST", "/api/accuse", {
      suspect_id: suspectId,
      method_id: methodId,
      cited_link_ids: citedLinkIds,
    }),
  getStatistics: () => request("GET", "/api/statistics"),
  getResolution: () => request("GET", "/api/resolution"),

  /* Milestone 5D: DSA Lab & What-if Endpoints (Authoritative C backend) */
  runBfs: (sourceId, destinationId) =>
    request("POST", "/api/graph/bfs", { source_id: sourceId, destination_id: destinationId }),
  runDfs: (startId) => request("POST", "/api/graph/dfs", { start_id: startId }),
  getComponents: () => request("GET", "/api/graph/components"),
  getHashTable: (key = "") =>
    request("GET", key ? `/api/dsa/hash?key=${encodeURIComponent(key)}` : "/api/dsa/hash"),
  getStack: () => request("GET", "/api/dsa/stack"),
  getExpressionTree: () => request("GET", "/api/dsa/expression-tree"),
  getCandidates: () => request("GET", "/api/dsa/candidates"),
  getAdjacency: () => request("GET", "/api/dsa/adjacency"),

  getWhatIf: () => request("GET", "/api/whatif"),
  enterWhatIf: () => request("POST", "/api/whatif/enter", {}),
  whatIfRemove: (linkId) => request("POST", "/api/whatif/remove", { link_id: linkId }),
  whatIfRestore: (linkId) => request("POST", "/api/whatif/restore", { link_id: linkId }),
  exitWhatIf: () => request("POST", "/api/whatif/exit", {}),
};
