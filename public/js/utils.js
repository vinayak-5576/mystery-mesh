/* Shared DOM escaping and visual presentation metadata helpers (no game logic). */

export function escapeHtml(str) {
  return String(str ?? "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

export function stripOuterQuotes(str) {
  return String(str ?? "").trim().replace(/^["\u201C]+|["\u201D]+$/g, "");
}

const SUSPECT_PORTRAITS = {
  S01: "assets/images/suspect-mira.jpg",
  S02: "assets/images/suspect-dev.jpg",
  S03: "assets/images/suspect-isha.jpg",
  S04: "assets/images/suspect-kabir.jpg",
};

const LOCATION_ASSETS = {
  L01: {
    image: "assets/images/bell-tower.jpg",
    subtitle: "Upper Belfry & Arcane Chime Mechanism",
  },
  L02: {
    image: "assets/images/archives.jpg",
    subtitle: "Locked Vault Ledgers & Registrar Cabinetry",
  },
  L03: {
    image: "assets/images/choir-room.jpg",
    subtitle: "Rehearsal Hall & Evening Roster Lectern",
  },
};

/* Presentation metadata only — real text & discovery status always come from the C API. */
const EVIDENCE_META = {
  C01: { category: "Register", typeLabel: "Arcane Boundary Log", icon: "seal" },
  C02: { category: "Register", typeLabel: "Official Entry Ledger", icon: "ledger" },
  C03: { category: "Physical", typeLabel: "Physical Residue Sample", icon: "artifact" },
  C04: { category: "Register", typeLabel: "Metal Acquisition Ledger", icon: "ledger" },
  C05: { category: "Recording", typeLabel: "Acoustic Cylinder Recording", icon: "waveform" },
  C06: { category: "Register", typeLabel: "Parchment Attendance Scroll", icon: "scroll" },
  C07: { category: "Certificate", typeLabel: "Wax-Sealed Certificate", icon: "certificate" },
  C08: { category: "Physical", typeLabel: "Recovered Fabric Fragment", icon: "artifact" },
  C09: { category: "Photograph", typeLabel: "Sepia Archival Photograph", icon: "photo" },
  C10: { category: "Certificate", typeLabel: "Sealed Epilogue Letter", icon: "certificate" },
};

export function getSuspectPortrait(suspectId) {
  return SUSPECT_PORTRAITS[suspectId] || "assets/images/suspect-mira.jpg";
}

export function getLocationAsset(locationId) {
  return (
    LOCATION_ASSETS[locationId] || {
      image: "assets/images/bell-tower.jpg",
      subtitle: "Academy Location",
    }
  );
}

export function getEvidenceMeta(evidenceId) {
  return (
    EVIDENCE_META[evidenceId] || {
      category: "Physical",
      typeLabel: "Collected Record",
      icon: "artifact",
    }
  );
}
