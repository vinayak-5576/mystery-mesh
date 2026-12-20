# MysteryMesh — Complete Gameplay Walkthrough

This walkthrough demonstrates a full 8–12 minute playthrough of **Case 01: The Thirteenth Chime** in **Player Mode** (followed by optional **DSA Lab** and **What-if Analysis** exploration), achieving **100 / 100 (Master Detective)**.

---

## Step 1: Review the Briefing & Suspects
1. Launch the game (`mingw32-make run`). You begin in **Player Mode** (`Mode: PLAYER`).
2. Read the opening briefing and case rules.
3. Open **1. Case briefing & suspects -> 3. View suspect dossiers** to review Mira, Dev, Isha, and Kabir's backgrounds, alibis, and opening statements.

---

## Step 2: Explore Locations & Collect Evidence (`C01`–`C09`)
Open **2. Locations & evidence -> 1. Explore locations**:
1. **Bell tower**: Inspect `C01` (Midnight seal), `C03` (Clapper imprint), `C05` (Thirteenth stroke), and `C08` (Torn red scarf).
2. **Archive**: Inspect `C02` (Personal pass register) and `C04` (Metal register), then choose **`[Search] Inspect the secondary registrar drawer`** (`ACT_ARCHIVE_DRAWER`). This unlocks and inspects **`C07` (Backup tuning certificate)**.
   - *(Note: Attempting to enter `C07` directly in Inspect by ID before searching the Archive drawer is blocked.)*
3. **Choir room**: Inspect `C06` (Voice seal roster) and `C09` (Rehearsal photograph).

---

## Step 3: Interrogate Suspects & Expose Contradictions (`K01`–`K04`)
Open **3. Interrogation & contradictions -> 1. Question a suspect**:
1. **Mira (`S01`)**:
   - Ask *"Where were you between 23:55 and 00:05?"* (`D_MIRA_ALIBI`).
   - Select **Present discovered evidence -> `C02` (Personal pass register)**.
   - Uncovers **Contradiction `K01`**. Ask her follow-up question to confirm the scarf was already snagged at `23:55`.
2. **Dev (`S02`)**:
   - Ask *"Were you inside the Bell tower during the midnight seal?"* (`D_DEV_ALIBI`).
   - Present **`C01` (Midnight seal)** -> uncovers **Contradiction `K02`**. Ask about the anonymous note to learn it used student-press ink.
3. **Kabir (`S04`)**:
   - Ask *"Could you have entered the tower or left a silver mark?"* (`D_KABIR_ALIBI`).
   - Present **`C04` (Metal register)** -> uncovers **Contradiction `K03`**. Ask what he was looking for to hear about Isha's endowment research.
4. **Isha (`S03`)**:
   - Ask *"What is hidden in the scholarship contract?"* (`D_ISHA_CONTRACT`).
   - Ask *"How did the thirteenth stroke produce a LOW recording?"* (unlocked because you inspected `C05`!).
   - Present **`C05` (Thirteenth stroke)** -> uncovers **Contradiction `K04`**.

*(Notice: Mira, Dev, and Kabir all lied for personal reasons, yet none of them is automatically guilty.)*

---

## Step 4: Organize Hypotheses & Connect Evidence on the Board
Open **4. Evidence board & hypotheses**:
1. *(Optional)* Choose **3. Create tentative hypothesis** to record a personal theory (for example, `C08 -> S02: "Could Dev have dropped his scarf?"`). Tentative hypotheses appear in your categorized board summary without affecting deductions or graph edges.
2. Choose **1. Connect two evidence cards** to establish:
   - **Link `E`**: `C08` + `C09` -> `explains away` (neutralizes the red-herring scarf).
   - **Link `A`**: `C01` + `C02` -> `places inside` (Mira, Dev, Isha were inside).
   - **Link `B`**: `C03` + `C04` -> `matches metal` (Dev, Isha, Kabir have Silver).
   - **Link `C`**: `C05` + `C06` -> `matches pitch` (Mira, Isha, Kabir have LOW voice seals).
   - *(Alternative Route: Connect **Link `D`** (`C05` + `C07` -> `matches pitch`) instead of `C`, or in addition to `C`.)*
3. Choose **2. View board summary** to review all four separated sections cleanly.

---

## Step 5: Make the Final Accusation
Return to the main menu and select **6. Make final accusation**:
1. Suspect: **`3. [S03] Isha`**
2. Method: **`1. [M01] reverse strike`**
3. Cited Links: **`A B C E`** (or **`A B D E`** for the backup route)

The verdict succeeds, unlocking epilogue **`C10` (Opened award letter)**, the full deduction walkthrough, and the **Investigation Statistics & Score Report** (`100 / 100 — Master Detective`).

---

## Step 6: Post-Solution What-if Analysis & DSA Lab Inspection
1. Select **7. Enter What-if Analysis** from the main menu:
   - Temporarily remove **`C`** -> observe Dev (`S02`) returning as a candidate and `INCIDENT -- C05` disappearing from the graph.
   - Restore/enable **`D`** (`C05 + C07`) -> observe **Isha** returning as the sole candidate and `INCIDENT -- C05` surviving through the backup path.
   - Exit What-if Analysis (`0`) -> your original solved state (`A, B, C, E`) is cleanly restored.
2. Select **8. Switch to DSA Lab Mode** and open **11. DSA Lab & graph tools** to inspect adjacency lists, trace `C03 -> C04 -> S02(Dev)` with BFS, inspect disconnected components (`C08 + C09`) with DFS, test circular queue wraparound, or probe IDs in the double-hashed table.
