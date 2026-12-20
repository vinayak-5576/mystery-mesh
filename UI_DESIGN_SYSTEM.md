# MysteryMesh — UI Design System (Milestone 5C)

## 1. Visual Direction & Theme

MysteryMesh uses a **cinematic dark academia** aesthetic inspired by archival mystery dossiers, candlelit gothic libraries, detective corkboards, and brass astronomical instruments.

- **Avoided Anti-Patterns**: No SaaS dashboard cards, no purple/neon gradients, no glossy glassmorphism, no emoji icons, no development labels in player-facing navigation.
- **Atmosphere**: Layered midnight navy shadows, warm antique gold rules, aged parchment confidential documents, crimson wax seals, painterly environmental scenes, corkboard grid canvas, and subtle SVG grain.

---

## 2. Color Palette

| Token | Hex | Role |
|---|---|---|
| `--bg-midnight` | `#0B1018` | Primary full-bleed canvas and atmospheric backdrop |
| `--bg-charcoal` | `#141820` | Dossier folders, sidebar, modals, workspace cards |
| `--bg-elevated` | `#1A202B` | Interactive surface hover/tab elevation |
| `--gold` | `#C9A96E` | Validated links, primary buttons, emblems, borders, hotspots |
| `--gold-bright` | `#DFC38D` | Hover highlights, active headings, selected cards |
| `--parchment` | `#E8DCC4` | Briefings, evidence sheets, notebook cards, epilogue letter (`C10`) |
| `--parchment-aged` | `#D8C7A6` | Parchment vignette edge shading |
| `--ink-dark` | `#1E1913` | Primary serif ink on parchment |
| `--wine` | `#842D38` | Crimson wax seals, 13th chime mark, contradictions, confronted badges |
| Amber / Dashed | `#D99B38` | Unverified working hypotheses (strictly separated from verified graph) |
| Ivory Glow | `#F7F0DE` | Active/selected thread on the Evidence Board |
| Muted Grey | `#7A828E` | Explained misleading evidence threads |

---

## 3. Typography (100% Local WOFF2)

Bundled in `public/assets/fonts/` (SIL Open Font License 1.1):

- **Display & Headings**: `Cinzel` (`500`, `600`, `700`) — uppercase wordmark, screen titles, dossier headers, resolution banner, and primary buttons.
- **Narrative Documents**: `Cormorant Garamond` (`400`, `400 italic`, `500`, `600`, `700`) — incident reports, evidence examination text, dialogue lines, suspect quotes, notebook cards, and unsealed epilogue letter.
- **UI Controls & Telemetry**: `Inter` (`400`, `500`, `600`) — sidebar navigation, progress indicators, filters, edge labels, and report metrics.

---

## 4. Milestone 5C Components

- **Interactive Evidence Board (`#view-board-root`, Cytoscape.js)**:
  - **Custom Cards**: Cover-art Incident node, archival-framed Suspect portraits (`interviewed` / `confronted` border indicators, zero culprit reveals in Player Mode), and inline XML-safe SVG-textured Evidence cards styled by category (`Register`, `Physical`, `Certificate`, `Photograph`, `Recording`).
  - **Thread Semantics**: Validated links (solid antique gold), Derived associations (subtle dotted gold-slate), Working hypotheses (dashed amber), Confirmed contradictions (crimson), Misleading explained pairs (dotted muted grey), and Selected thread (illuminated ivory).
  - **Workspace Controls**: Collapsible Evidence Tray, Contextual Inspector, Connection Legend with layer toggles, fullscreen investigation mode, persistent per-case dragged node positions (`localStorage`), search & category filters, click-to-connect, drag-to-connect, and mobile Pair & Relation Builder.
- **Official Final Accusation (`#view-accusation-root`)**: Four-stage formal report (`Stage 1: Who`, `Stage 2: How`, `Stage 3: Proof`, `Stage 4: Review`) with manual proof link selection, rejection status banners, and read-only lock after solve.
- **Ceremonial Case Resolution (`#view-resolution-root`)**: `CASE SOLVED` crest, confirmed culprit portrait, confirmed method, cited proof chain, animated unsealing of `C10` scholarship letter, chronological reconstruction, and **Investigation Performance Report** (`rank_title`, 11 telemetry metrics, and transparent score breakdown).

---

## 5. Assets & Licensing

| Asset | Path | Source / License |
|---|---|---|
| Cytoscape.js v3.30.4 | `public/assets/vendor/cytoscape/cytoscape.min.js` | MIT License (`public/assets/vendor/cytoscape/LICENSE`) |
| Midnight Gothic Academy Hero & Case 01 Cover | `public/assets/images/landing-academy.jpg`, `case01-chime-cover.jpg` | Original generated dark-academia artwork |
| Bell Tower, Archives, Choir Room Interiors | `public/assets/images/bell-tower.jpg`, `archives.jpg`, `choir-room.jpg` | Original generated 16:9 painterly scenes |
| Mira, Dev, Isha, Kabir Portraits | `public/assets/images/suspect-*.jpg` | Original generated 3:4 painterly portraits |
| Cinzel, Cormorant Garamond, Inter | `public/assets/fonts/*.woff2` | Google Fonts (SIL OFL 1.1), bundled locally |
| Midnight Bell Chimes | `public/assets/audio/chime-regular.wav`, `chime-thirteenth.wav` | Synthesized locally via additive bell harmonics |

---

## 6. Milestone 5D DSA Visualisation Laboratory & What-if Sandbox

- **Semantic Lab Accents**: Sky cyan (`#5DA8D9`) and teal (`#5EEAD4`) for active graph traversal/stack top/queue pointers; emerald (`#9BD0A8`) for `TRUE` proof nodes and hash hits; crimson (`#842D38`) for `FALSE` proof nodes, collisions, and sandbox removals; neutral bronze for pending alternative leaves (`D`).
- **Evidence Board Enhancements (5D Part 1)**: Contextual Inspector starts collapsed until node/edge selection, sidebar auto-collapses on `<= 1400px` desktops, Zoom `+` / `-` buttons sit directly beside `Fit All`, and non-overlapping column spacing (`L01=110`, `L02=480`, `L03=850`) keeps all discovered cards distinct at `1366x768`.
- **9 Laboratory Visualisers (`public/js/dsa-lab.js`, `dsa-player.js`, `dsa-graphs.js`, `dsa-structures.js`, `whatif.js`, `public/css/dsa-lab.css`)**:
  - Shared trace animation controller (`Play/Pause`, `Prev/Next`, `Restart`, `Final`, `0.5x–4x`, execution log jump, pseudocode highlighter, and separated Core vs Trace Complexity card).
  - Fullscreen **Faculty Presentation Mode** (`F` / `Esc`, `ArrowLeft` / `ArrowRight`, `Space`, `Home`, `End`) + **Guided 5-Min Demo**.
  - `body.reduced-motion` and `@media (prefers-reduced-motion: reduce)` honored across all visualisers and What-if state updates; never alters solved C state outside `/api/whatif/*`.
