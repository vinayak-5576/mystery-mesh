/* Intentional Evidence Board positioning, card SVG textures & per-case layout persistence. */
import { escapeHtml, getEvidenceMeta } from "./utils.js?v=5d";

const STORAGE_PREFIX = "mysterymesh_board_pos_v1_";

export function loadSavedPositions(caseId) {
  if (!caseId) {
    return {};
  }
  try {
    const raw = localStorage.getItem(`${STORAGE_PREFIX}${caseId}`);
    return raw ? JSON.parse(raw) : {};
  } catch (_) {
    return {};
  }
}

export function saveNodePosition(caseId, nodeId, pos) {
  if (!caseId || !nodeId || !pos) {
    return;
  }
  try {
    const map = loadSavedPositions(caseId);
    map[nodeId] = { x: Math.round(pos.x), y: Math.round(pos.y) };
    localStorage.setItem(`${STORAGE_PREFIX}${caseId}`, JSON.stringify(map));
  } catch (_) {}
}

export function clearSavedPositions(caseId) {
  if (!caseId) {
    return;
  }
  try {
    localStorage.removeItem(`${STORAGE_PREFIX}${caseId}`);
  } catch (_) {}
}

/* Compute an intentional non-overlapping corkboard arrangement by vertex role & location. */
export function computeInitialNodePositions(nodes, collectedEvidence) {
  const positions = {};
  const suspectNodes = nodes.filter((n) => n.type === "SUSPECT");
  const evidenceNodes = nodes.filter((n) => n.type === "EVIDENCE");

  positions.INCIDENT = { x: 480, y: 68 };

  const suspectCount = Math.max(suspectNodes.length, 1);
  const suspSpan = 720;
  const suspStart = 480 - suspSpan / 2;
  suspectNodes.forEach((s, idx) => {
    const x =
      suspectCount === 1
        ? 480
        : suspStart + (idx * suspSpan) / (suspectCount - 1);
    positions[s.id] = { x: Math.round(x), y: 215 };
  });

  /* Group discovered evidence tightly by location columns to maximize card scale. */
  const locBuckets = { L01: [], L02: [], L03: [], OTHER: [] };
  evidenceNodes.forEach((evNode) => {
    const full = (collectedEvidence || []).find((e) => e.id === evNode.id);
    const lid = full?.location_id || "OTHER";
    if (locBuckets[lid]) {
      locBuckets[lid].push(evNode);
    } else {
      locBuckets.OTHER.push(evNode);
    }
  });

  const groupCenters = { L01: 110, L02: 480, L03: 850, OTHER: 480 };
  Object.entries(locBuckets).forEach(([lid, list]) => {
    const cx = groupCenters[lid] || 480;
    list.forEach((node, idx) => {
      const col = idx % 2;
      const row = Math.floor(idx / 2);
      const offsetX = list.length === 1 ? 0 : col === 0 ? -94 : 94;
      positions[node.id] = {
        x: Math.round(cx + offsetX),
        y: Math.round(375 + row * 126),
      };
    });
  });

  return positions;
}

/* Generate crisp SVG physical card backgrounds rendered cleanly inside Cytoscape nodes. */
export function buildEvidenceCardSvgUri(evNode, collectedItem) {
  const meta = getEvidenceMeta(evNode.id);
  const isParchment = meta.category === "Register" || meta.category === "Certificate";
  const isPhoto = meta.category === "Photograph";
  const isRecording = meta.category === "Recording";

  const bgTop = isParchment ? "#EFE3CA" : isPhoto ? "#24221F" : "#181E29";
  const bgBot = isParchment ? "#DAC7A1" : isPhoto ? "#181614" : "#11151D";
  const borderCol = isParchment ? "#8E7348" : isRecording ? "#C9A96E" : "#A38858";
  const textCol = isParchment ? "#221B13" : "#EDE6D8";
  const subCol = isParchment ? "#5E4B35" : "#B9B0A0";
  const pinCol = "#842D38";

  const titleRaw = String(evNode.name || collectedItem?.title || evNode.id);
  const titleShort = titleRaw.length > 22 ? `${titleRaw.slice(0, 21)}...` : titleRaw;
  const locLabel = collectedItem?.location_name || meta.category;

  let glyph = `<rect x="136" y="14" width="16" height="12" rx="1" fill="none" stroke="${borderCol}" stroke-width="1.4"/>
               <line x1="140" y1="18" x2="148" y2="18" stroke="${borderCol}" stroke-width="1.2"/>
               <line x1="140" y1="22" x2="146" y2="22" stroke="${borderCol}" stroke-width="1.2"/>`;
  if (isRecording) {
    glyph = `<path d="M132 21 L136 16 L140 25 L144 13 L148 24 L152 19" fill="none" stroke="#DFC38D" stroke-width="1.5"/>`;
  } else if (isPhoto) {
    glyph = `<rect x="132" y="13" width="22" height="14" fill="none" stroke="#C9A96E" stroke-width="1.3"/>
             <circle cx="139" cy="18" r="2" fill="#C9A96E"/><path d="M135 25 L142 20 L150 25" fill="none" stroke="#C9A96E" stroke-width="1.2"/>`;
  } else if (meta.category === "Certificate") {
    glyph = `<circle cx="144" cy="20" r="6" fill="#842D38" stroke="#DFC38D" stroke-width="1"/>`;
  } else if (meta.category === "Physical") {
    glyph = `<polygon points="144,12 147,18 153,20 147,22 144,28 141,22 135,20 141,18" fill="none" stroke="#DFC38D" stroke-width="1.3"/>`;
  }

  const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="168" height="96" viewBox="0 0 168 96">
    <defs>
      <linearGradient id="g" x1="0" y1="0" x2="0" y2="1">
        <stop offset="0%" stop-color="${bgTop}"/>
        <stop offset="100%" stop-color="${bgBot}"/>
      </linearGradient>
    </defs>
    <rect x="2" y="6" width="164" height="88" rx="3" fill="url(#g)" stroke="${borderCol}" stroke-width="1.5"/>
    <rect x="6" y="10" width="156" height="80" rx="2" fill="none" stroke="${borderCol}" stroke-width="0.6" opacity="0.45"/>
    <circle cx="84" cy="8" r="4.5" fill="${pinCol}" stroke="#DFC38D" stroke-width="1"/>
    <rect x="12" y="15" width="38" height="16" rx="2" fill="${isParchment ? "#1E1913" : "#252B36"}" stroke="${borderCol}" stroke-width="0.9"/>
    <text x="31" y="26" text-anchor="middle" font-family="Georgia,serif" font-size="10" font-weight="bold" fill="#DFC38D">${escapeHtml(evNode.id)}</text>
    ${glyph}
    <text x="12" y="51" font-family="Georgia,serif" font-size="12.5" font-weight="bold" fill="${textCol}">${escapeHtml(titleShort)}</text>
    <line x1="12" y1="60" x2="156" y2="60" stroke="${borderCol}" stroke-width="0.7" opacity="0.4"/>
    <text x="12" y="76" font-family="Arial,sans-serif" font-size="9.5" letter-spacing="0.4" fill="${subCol}">${escapeHtml(meta.category.toUpperCase())} &#8226; ${escapeHtml(locLabel.toUpperCase())}</text>
  </svg>`;

  return `data:image/svg+xml;utf8,${encodeURIComponent(svg)}`;
}
