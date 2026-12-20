# MysteryMesh — Story Bible: Case 01 (The Thirteenth Chime)

> **Spoiler Warning**: This document contains the full canonical plot, character secrets, contradictions, and solution for *Case 01: The Thirteenth Chime*.

---

## 1. Premise & Core Mystery

At **Asterfall Academy**, the ancient midnight bell names the winner of the Founder's Scholarship on the stroke of midnight. Tonight, the sealed belfry rang **thirteen times**. On the thirteenth stroke, the drawn winner's name faded from the scholarship ledger. Only four students held entry passes for the night.

- **Culprit**: **Isha** (`S03`, Student editor)
- **Method**: **Reverse strike** (`M01`)
- **True Motive**: Isha discovered from academy records that scholarship winners must surrender their voice to the tower for seven years. When she learned her own name was drawn, she struck the bell in reverse (`LOW / REVERSE`) to erase her own name.

---

## 2. Character Backgrounds, Motives, Alibis & Secrets

| ID | Name | Role | Pass # | Metal Attunement | Voice Seal | Background & Suspicion Factor | Personal Secret (Why They Lie) |
|---|---|---|---|---|---|---|---|
| `S01` | **Mira** | Bell apprentice | `17` | Copper | LOW | Maintained the belfry mechanism for two winters; passed over for senior apprentice. Works directly with the bell. | Snuck into the belfry at 23:57 to jam the clapper latch out of jealousy; froze behind the frame and witnessed a cloaked figure strike the bell in reverse. |
| `S02` | **Dev** | Choir lead | `24` | Silver | HIGH | Star vocalist and scholarship frontrunner; his torn red scarf hangs directly from the bell lever (`C08`). | Entered the tower at 23:56 after receiving an unsigned lure note written in student-press ink; hid on the lower landing until the door unsealed. |
| `S03` | **Isha** | Student editor | `31` | Silver | LOW | Investigative editor of the academy chronicle; studied past scholarship recipients and read the hidden seven-year contract. | **The culprit.** Lured Dev upstairs as a distraction, slipped into the belfry, and struck the thirteenth chime in reverse to erase her own name. |
| `S04` | **Kabir** | Night archivist | `48` | Silver | LOW | Controls the archive vaults and issued all night passes; struggling with personal academy debts and broke curfew in the Archive. | Panicked because he shares Silver + LOW traits and broke into the main archive cabinet to read the endowment contract; never entered the tower. |

---

## 3. Chronological Sequence of Events

1. **18:20 — Afternoon Choir Rehearsal**: Dev's red scarf (`C08`) snags and tears on the bell lever. Isha captures a rehearsal photograph (`C09`) showing the torn cloth with its white repair stitch already hanging there.
2. **Week Prior — Archive Research**: Isha asks Kabir (`S04`) for old endowment binders and discovers the hidden seven-year voice-surrender clause in the Founder's Scholarship contract.
3. **23:40 — Archive Curfew Break**: Kabir secretly opens the main archive cabinet to read the contract himself and notices the **secondary registrar drawer** (holding `C07`) left slightly ajar.
4. **23:55 — Mira's Sabotage Attempt**: Mira (`S01`, Pass `#17`) climbs up behind the bell frame hoping to jam the latch, noticing Dev's torn red scarf already on the lever.
5. **23:56 — Dev Lured to the Stairwell**: Dev (`S02`, Pass `#24`) enters the lower stairwell following an unsigned note in student-press ink.
6. **23:57 — Isha Enters**: Isha (`S03`, Pass `#31`) enters the upper belfry in a dark academy cloak.
7. **23:58 — Tower Door Seals**: The belfry occupancy strip (`C01`) logs passes `17`, `24`, and `31` inside from `23:58` to `00:02`. Kabir (`48`) remains outside.
8. **00:00:00–00:00:12 — Twelve Chimes**: The clockwork rings twelve normal chimes; the scholarship ledger draws **Isha** (`C10`).
9. **00:00:13 — The Thirteenth Chime**: Isha pulls the lever in reverse, gripping above Dev's pre-existing scarf. The bell imprints a **Silver crescent** (`C03`) and records **LOW / REVERSE** (`C05`), erasing Isha's name from the ledger.
10. **00:02 — Door Reopens**: All three students exit; the investigation begins.

---

## 4. Evidence Dependencies & Proof Logic

### Discoverable Records (`C01`–`C09`) & Epilogue (`C10`)
- **Freely discoverable**: `C01`, `C03`, `C05`, `C08` (Bell tower); `C02`, `C04` (Archive); `C06`, `C09` (Choir room).
- **Condition-gated**: `C07` (Backup tuning certificate) requires performing location action `ACT_ARCHIVE_DRAWER` (*Inspect the secondary registrar drawer*) in the Archive. Direct `C07` ID lookup is blocked until unlocked.
- **Epilogue**: `C10` (Opened award letter) remains sealed until a valid accusation solves the case.

### Formal Proof Rules (`A B AND C D OR AND`)
- **Link `A` (`C01 + C02`, `places inside`)**: Mira (`17`), Dev (`24`), Isha (`31`) were inside. Eliminates Kabir.
- **Link `B` (`C03 + C04`, `matches metal`)**: Dev, Isha, Kabir have Silver attunements. Eliminates Mira.
- **Link `C` (`C05 + C06`, `matches pitch`)**: Mira, Isha, Kabir have LOW voice seals. Eliminates Dev.
- **Link `D` (`C05 + C07`, `matches pitch`, backup route)**: Registrar's backup certificate confirms Dev is the only HIGH seal, producing the same LOW group `{Mira, Isha, Kabir}`.
- **Link `E` (`C08 + C09`, `explains away`, red herring)**: Proves Dev's scarf tore at `18:20`, neither convicting nor clearing Dev.

---

## 5. Contradictions (`K01`–`K04`)

Catching an innocent suspect lying reveals their hidden motive/context, **never** automatic guilt:

| ID | Suspect | Claim Node | Refuting Evidence | Unlocked Confession & Finding |
|---|---|---|---|---|
| `K01` | Mira (`S01`) | `D_MIRA_ALIBI` (claimed leaving pass `#17` on a bench stops tracking) | `C02` | Admits sneaking behind the bell frame; saw a cloaked operator grip *above* Dev's already-present scarf (`D_MIRA_CONFESS`). |
| `K02` | Dev (`S02`) | `D_DEV_ALIBI` (claimed `#24` was not in the tower at midnight) | `C01` | Admits being lured by an unsigned note in student-press ink (`D_DEV_CONFESS`); points to `C09` rehearsal photo. |
| `K03` | Kabir (`S04`) | `D_KABIR_ALIBI` (claimed Copper attunement) | `C04` | Admits lying due to debts; reveals Isha researched endowment binders and the Archive's secondary drawer was ajar (`D_KABIR_CONFESS`). |
| `K04` | Isha (`S03`) | `D_ISHA_PITCH_CLAIM` (claimed a singer could spoof `LOW` by humming) | `C05` | Drops acoustic spoof claim and turns guarded (`D_ISHA_GUARDED`). |

---

## 6. Correct Solution & Alternative Paths

- **Primary Route**: `A + B + C` (+ optional `E`), accusing **Isha (`S03`)** with **reverse strike (`M01`)**.
- **Alternative (Backup) Route**: `A + B + D` (+ optional `E`), using `C07` unlocked from the Archive's secondary registrar drawer instead of `C06`.
- **Both Routes** satisfy `(A AND B) AND (C OR D)` and intersect candidate sets down to the sole survivor **Isha**.
- **No Deadlocks**: Contradictions, unlocked dialogue branches, and tentative hypotheses enrich the investigation and score, but `C01`–`C09` are always reachable without mandatory dialogue gates.
