# MysteryMesh | Interactive Mystery Solver

**DSA lab project • C17 engine • Local web interface • Design and implementation brief**

Build one investigation that can be solved in 5–8 minutes and demonstrated in 3. A player connects records, tests a theory and defends an accusation. The engine can explain what changes when one piece of evidence disappears. Keep all names and rules in a case file so a second story can use the same code.

## 1. The player experience

**Case 01 · The Thirteenth Chime**

> At Asterfall Academy, the midnight bell names the winner of the Founder's Scholarship. Tonight it rang thirteen times. On the last stroke, a name faded from the ledger. The door was sealed. Four students had permission to enter. Who made the bell ring again, and how?

The case briefing establishes the rules. Exactly one of the four students acted alone. Only someone physically inside the tower at midnight could operate the bell. The tower records and the magical signatures in this case are reliable. Attunements cannot be borrowed or imitated. A student's statement can be mistaken. All the magic the player needs to understand is explained on the cards.

**Opening scene.** Start with the sound of twelve chimes shown as twelve tick marks and a thirteenth mark out of place. Allow skip and mute. Leave a blank strip in the scholarship ledger. The four portraits are equally prominent.

**Investigation.** Explore three locations in any order. Click a record to read it and pin it. Talk to each student through one short statement in their dossier. Keep the brief and a glossary accessible. No typing or prior fantasy knowledge is needed.

**Evidence board.** Select two pinned cards and label their relationship. Offer “places inside”, “matches metal”, “matches pitch” and “explains away”. A valid link adds a labelled solid line and an explanation. A wrong link changes nothing and gives a short, non-spoiling response. Example — “The fibres tell you who owns the scarf. Can you date when it snagged?” Return opaque handles only for links already validated.

**Verdict.** Choose a suspect, a method and the connected pairs that justify the answer. Give feedback on missing proof without naming the culprit. After success, reveal the motive and walk through the deductions. No time penalty or permanent lockout.

**Lab view.** A collapsible drawer shows the real C operations for the last action. Show the queue, visit order, selected path, stack top, hash probes or evaluated tree as appropriate. Keep the normal game uncluttered. After solving, enable a “What if?” sandbox that can remove or restore a link without altering the solved record.

## 2. Case writer's sheet · spoilers

| Suspect | Role | First statement |
|---|---|---|
| Mira | Bell apprentice | “I heard a low note after the twelfth. The bell is supposed to go silent.” |
| Dev | Choir lead | “Yes, the red scarf is mine. I lost it during rehearsal.” |
| Isha | Student editor | “Everyone keeps asking who wanted to win. Did anybody read the contract?” |
| Kabir | Night archivist | “I issued the entry passes. A pass alone doesn't tell you who used it.” |

All four are eligible. No portrait, role or statement is proof. The selected name remains sealed until the end.

### Records the player can discover

| ID | Place | Record | Text to put on the card |
|---|---|---|---|
| C01 | Bell tower | Midnight seal | The tower sealed at 23:58 and reopened at 00:02. Its occupancy strip shows 17, 24 and 31 throughout. No other person was inside. |
| C02 | Archive | Personal pass register | The tower tracks the owner, even when the pass is left behind. Mira 17 · Dev 24 · Isha 31 · Kabir 48. |
| C03 | Bell tower | Clapper imprint | The extra strike left a silver crescent. The bell copies the operator's own metal attunement at the instant of use. |
| C04 | Archive | Metal register | Silver — Kabir, Isha, Dev. Copper — Mira. Each person has one permanent attunement. |
| C05 | Bell tower | Thirteenth stroke | The recording reads LOW / REVERSE. A reverse stroke erases the selected name. LOW is the operator's permanent voice seal, independent of the note they sing. |
| C06 | Choir room | Voice seal roster | Low — Mira, Kabir, Isha. High — Dev. These seals are fixed at enrolment. |
| C07 | Archive | Backup tuning certificate | The four students have either high or low seals. Dev is the only high seal. The certificate carries the registrar's stamp. |
| C08 | Bell tower | Torn red scarf | A strip of fabric marked DEV hangs from the lever. The tear has no timestamp. |
| C09 | Choir room | Rehearsal photograph | At 18:20 the same torn strip was already on the lever. The photograph shows its distinctive white repair stitch. |
| C10 | Archive, after success | Opened award letter | “Isha, your name was drawn. The winner must surrender their voice to the tower for seven years.” Isha struck the bell in reverse to erase her own name. |

Make C01–C09 freely discoverable. C10 is an epilogue and must never be needed to win. Have C07 take an extra inspection of the archive drawer so finding a backup route feels rewarding.

### Private validation rules

| Link | Pair in either order | Label | Consequence |
|---|---|---|---|
| A | C01 + C02 | places inside | Mira, Dev and Isha were inside. |
| B | C03 + C04 | matches metal | Dev, Isha and Kabir have silver attunements. |
| C | C05 + C06 | matches pitch | Mira, Isha and Kabir have low seals. |
| D | C05 + C07 | matches pitch | A second record confirms the same low-seal group. |
| E | C08 + C09 | explains away | The scarf was already there. It cannot identify the operator and does not clear Dev. |

In production, store these consequences as sets of suspect IDs in private case data. C and D are two ways to document the same condition. Neither counts twice. Let the player read the actual records and choose a relation before revealing the resulting group.

**Method choices** — reverse strike, torn ledger page, forged entry pass. Only the reverse strike explains C05. The motive is a reward for solving, never a required guess.

### Why this mystery works

| Evidence accepted | People still consistent with the evidence |
|---|---|
| None | Mira, Dev, Isha, Kabir |
| A | Mira, Dev, Isha |
| A and B | Dev, Isha |
| A and C | Mira, Isha |
| B and C | Isha, Kabir |
| A and B and either C or D | Isha |

The case works in any order. Removing the only pitch proof brings Dev back. With both C and D present, removing just C leaves Isha as the sole candidate. These two outcomes give the examiner a useful way to test the program.

## 3. Turn the lab exercises into game mechanics

| C module | Player action | Implementation and cost |
|---|---|---|
| graph.c | Pin records and accept a connection | Undirected adjacency lists using singly linked neighbours. Add both directions. A duplicate check scans the relevant neighbours. Space O(V + E). |
| queue.c and bfs.c | Trace the shortest chain between two visible cards | BFS with a circular array queue, visited flags and parent indices. Mark on enqueue. O(V + E) time, O(V) working space. |
| dfs.c | Find all groups of connected evidence | Start DFS at each unvisited visible node. Display detached groups and isolated cards. O(V + E) time. |
| hash.c | Resolve a card or suspect ID such as C05 | Implement a hash table in C. Double hashing fits a lab covering collision resolution. Use a prime capacity and a nonzero second step smaller than the capacity. Bound the probe loop. Average O(1) at modest load, worst O(table capacity). |
| stack.c | Undo the last validated link | Store accepted link IDs. Push and pop take O(1). Recompute affected deductions and graph after a pop. The full undo operation costs more than the pop. |
| expression.c | Check if the submitted evidence is complete | Build a binary expression tree from postfix using a stack. Evaluate it by postorder traversal in O(T) for T tree nodes. |
| verdict.c | Determine who fits the facts | Intersect the suspect sets for active mandatory conditions. A simple scan costs O(S × R) for S suspects and R applicable rules. |

**Why the expression tree matters.** The lab exercise of creating a tree from postfix has an exact use here. Store the case's proof requirement as `A B AND C D OR AND`. Push leaves. At an operator, pop the right subtree and then the left. Reject underflow and leftover roots. The tree means `(A AND B) AND (C OR D)`. Leaf values come from the accepted links the player cites. A missing link means incomplete proof. It does not mean everyone outside its group is innocent.

**Keep three questions separate.** BFS answers “How are these connected?” DFS answers “Which records form a group?” The proof tree and set intersection answer “Is this conclusion supported?” A short path, a high degree and a convincing story do not prove guilt.

### Graph contract

- Use stable internal indices for the vertices. The ID table resolves external string IDs once per request. Look up the fixed case catalog, then check visibility separately.
- Show the incident, four suspects and inspected records. Keep location names as filters. Avoid automatic location edges that would connect unrelated evidence.
- For each accepted A–D, add the pair edge, connect the incident to the observation (C01, C03 or C05), then connect the paired register to every matching suspect. Use “consistent with” on these last edges. E only joins C08 and C09.
- For example, after B, a shortest path from C03 to Dev is C03 → C04 → Dev. After A and B, the graph can contain cycles. No traversal should loop. A path through a suspect is an association, never a new proof.
- Rebuild derived edges from the remaining accepted links on undo. Deduplicate identical edges. The incident–C05 edge must survive while either C or D is active. Free old neighbour lists. Keep links in stable order for reproducible traces.

### Verdict contract

1. Resolve the selected suspect, method and cited link IDs on the server. Reject unknown IDs or claims about links the player never validated.
2. Evaluate the expression tree against the cited links. If incomplete, return a message such as “You connected the tower and the metal. Which voice seal operated the bell?”
3. Start with all suspects and intersect the groups supported by cited proof links. An empty result signals inconsistent evidence. Two or more candidates means insufficient proof. E never constrains the result.
4. Accept only a single remaining candidate who matches the accusation, with the correct method. Reveal C10 and an explanation. Never implement the verdict as a comparison against a hardcoded name.
5. During play, show accepted observations and their groups. Keep the final intersection behind a player action. Let the player form a theory before seeing the computed answer.

## 4. Technical design

**Recommended setup** — one Windows laptop, one local player, a C17 executable and a browser. Use CivetWeb for HTTP, cJSON for reading data and writing responses, and plain HTML, CSS and JavaScript for the screens. Cytoscape.js can draw the board. Bundle frontend dependencies locally for an offline demo. Implement each assessed structure and traversal in C. Confirm the course allows supporting libraries before integrating them. If external libraries are restricted, the standalone C console remains a complete playable version.

**Project layout**

| Path | Responsibility |
|---|---|
| `src/core/` | Case model, structures, algorithms, link validation, session, traces and verdict. No browser dependencies. |
| `src/cli/main.c` | Text commands that call the same core functions as the web interface. |
| `src/web/server.c` | Serve only the public directory, parse input and call the core. Bind to 127.0.0.1. Serialize changes to the single game session. |
| `cases/chime.json` | Private story, card text, suspect IDs, accepted pairs, matching groups, method, postfix tokens and epilogue. |
| `public/` | index.html, styles.css, app.js, board.js, local art, fonts and renderer. |
| `tests/` | C unit tests, a tiny second fixture, end-to-end commands and expected results. |
| `vendor/` | Pinned third-party dependencies and their licences. |

Keep private case data outside the web root. The browser should receive visible evidence and results only. Running on the player's laptop does not protect the local case file from someone deliberately opening it.

**Small API**

| Request | C response |
|---|---|
| GET /api/state | Briefing, location list, visible records, suspects, accepted links and progress |
| POST /api/inspect | Newly examined card and lookup trace |
| POST /api/link | Validate two IDs and a relationship, then return the board changes |
| POST /api/undo | Return rebuilt graph, evidence groups and history depth |
| POST /api/path | Return BFS visit order, queue events and reconstructed path or no path |
| GET /api/components | Return DFS visit order and component IDs |
| POST /api/accuse | Return verdict, feedback and, on success, the reconstruction |
| POST /api/reset | Clear all session data and return the starting state |

**Browser layout** — a slim location and evidence list on the left, a large movable board in the middle, and an inspector on the right for reading evidence. Put “Trace”, “Undo”, “Find groups” and “Accuse” above the board. Use a midnight blue desk, warm paper cards, brass clock details and readable text. Distinguish card types with icons and labels as well as colour. Show the chosen label on every accepted connection. Support selecting two cards by click so dragging is optional.

## 5. Build sequence and stopping points

| Milestone | Build | Exit test |
|---|---|---|
| 1. Paper puzzle | Print or show C01–C09 shuffled with the briefing. Hide C10 and the answer table. | Two classmates can explain the method and identify the same culprit without the author helping. Record where they get stuck. |
| 2. C console | Start with a constant case struct, ID lookup, accepted links, proof tree, intersection, undo and verdict. | An unsupported correct guess fails. A complete accusation succeeds. Removing pitch proof restores Dev. |
| 3. Graph lab | Add linked adjacency lists, circular queue, BFS, DFS and traces. | Trace C03 to Dev. Show the scarf pair as a separate component. Demonstrate undo. |
| 4. Case file and API | Move the initial fixture into private JSON, validate on load, serve locally. | The console and API give identical results for one recorded playthrough. |
| 5. Web board | Add the location list, dossiers, connection tool, inspector, verdict and lab view. | Finish the case offline with no terminal input. Test reset and a page refresh. |
| 6. Evaluation | Run edge cases, time two new players, prepare a three-minute walkthrough and short README. | A teammate can launch the demo on a clean lab machine, explain the structures and recover using the console. |

**Scope boundary.** Skip logins, multiplayer, generated dialogue, 3D environments, a cloud database and fabricated guilt percentages. Do not add a heap for the sake of a checklist. If the rubric requires a BST, add a timeline indexed by (time, record ID) and show inorder traversal. A plain BST can degrade to linear height.

**Second case, only after milestone 6.** “The Missing Answer Sheet” is a 90-second campus tutorial. Three invigilators had access to an exam room. A desk log puts Nila and Arun inside. A stamped collection pouch was handled by Arun and Zoya. The same person had to be present and handle the pouch. Two links give Arun. The sheet was filed in a supplementary booklet. Pair a filing slip with the booklet number as proof of the method. Use a separate data file with the postfix rule `INSIDE POUCH AND FILED AND`. Even if the tutorial is cut, test the loader with a second tiny fixture to catch hardcoded names and IDs.

## 6. Acceptance checks

- Test all 16 combinations of A, B, C and D, with E both on and off. Exactly three combinations per E state satisfy the tree. Each must leave Isha alone. All other combinations must retain at least two candidates.
- Verify all four accusations with complete proof. Reject a wrong method, a correct guess with insufficient proof, hidden cards, a wrong label, a self-link, a duplicate reversed pair and a forged link ID.
- Test a disconnected path, a cycle, a start node equal to the goal, an isolated card, queue wraparound, an empty undo and two different IDs colliding in the hash table.
- Load a malformed postfix rule and a case with an unknown suspect. Fail clearly without starting a broken case. Test repeated reset and memory cleanup.
- Verify the browser never receives C10, unseen card text, full solution rules or a winning ID before success. Use real C traces for every lab view.
- Record actual solve time, hints used and wrong accusations in playtests. The time targets here are design goals.

### Three-minute presentation

1. **0:00–0:30** — Open the case. Point out the thirteenth tick. Ask the audience whether a scarf on a lever proves who pulled it.
2. **0:30–1:10** — Link the scarf to the rehearsal photo. Join the tower records and metal records. Two candidates remain. Use a prepared demo checkpoint to skip reading time if needed.
3. **1:10–1:40** — Trace C03 to Dev with BFS. Show the queue. Use DFS to show the separate scarf group.
4. **1:40–2:20** — Try accusing Isha without voice proof. Add C05 and C06, choose the reverse strike, and resubmit. Expand the expression tree.
5. **2:20–3:00** — In the sandbox remove the pitch link. Dev returns. Restore it, add the backup register and remove the original again. Explain why OR changes the outcome.

## 7. First instruction for Antigravity

Copy this prompt with the brief in the project folder.

> Read this MysteryMesh brief. Implement only the standalone C17 console milestone and its tests first. Use a constant case fixture behind a generic Case interface. Implement the ID hash table with double hashing, an undo stack, a postfix-to-binary-expression-tree builder, postorder evaluation, candidate intersection and evidence-backed verdicts. Use the exact case consequences and method in this brief. Keep case facts out of algorithm code. Provide inspect, link, undo, status, accuse, reset and quit commands. Include a Windows build command and a sample playthrough. Compile with warnings enabled, run the tests and report actual results. Include all 32 proof combinations with the optional scarf link. Explain how memory ownership works. Stop before adding the graph, HTTP or UI so we can review the logic.

**What to learn before the viva** — draw a linked adjacency list, trace queue indices by hand, explain a hash collision, build the proof tree from its postfix tokens, and predict the result of removing a link before running it.

## 8. References for the team

These are design and engineering references. The Asterfall story and the evidence rules above are original.

- [Social Detective](https://github.com/Parth-why/detective-structure) — closest reference for connecting a DSA course to detective gameplay. Its implementation uses Python and Flask.
- [Investiga](https://github.com/rodolfomfabreu/Investiga) — C investigation project with trees and hash tables. Look at its console organisation.
- [The Midnight Exchange](https://github.com/TobilobaLucas/casefile) — evidence board, suspect interviews and the requirement to support an accusation with exhibits.
- [SQL Murder Mystery](https://github.com/NUKnightLab/sql-mysteries) — a useful example of making the technical learning objective part of the investigation.
- [Making Clues](https://thealexandrian.net/wordpress/46338/roleplaying-games/random-gm-tips-making-clues) — advice on giving players multiple routes to a deduction. This short case uses a backup voice record and leaves all essential cards accessible.
- [CivetWeb embedding guide](https://github.com/civetweb/civetweb/blob/master/docs/Embedding.md) · [cJSON](https://github.com/DaveGamble/cJSON) · [Cytoscape.js](https://js.cytoscape.org/) — supporting libraries. Use the renderer only for display and interaction.
