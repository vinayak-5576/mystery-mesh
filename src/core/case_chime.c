#include "case_chime.h"

#include <stddef.h>

static SuspectSet make_set_3(int a, int b, int c) {
    SuspectSet s;
    suspect_set_init_empty(&s, 4);
    suspect_set_add(&s, a);
    suspect_set_add(&s, b);
    suspect_set_add(&s, c);
    return s;
}

static SuspectSet make_set_all_4(void) {
    SuspectSet s;
    suspect_set_init_all(&s, 4);
    return s;
}

const Case *case_get_thirteenth_chime(void) {
    static Case chime_case;
    static bool initialized = false;

    if (!initialized) {
        chime_case.id = "CASE01";
        chime_case.title = "Case 01: The Thirteenth Chime";
        chime_case.incident_label = "Thirteenth Chime";
        chime_case.difficulty = "Intermediate";
        chime_case.estimated_duration = "8-12 min";
        chime_case.briefing =
            "At Asterfall Academy, the midnight bell names the winner of the Founder's "
            "Scholarship. Tonight it rang thirteen times. On the last stroke, a name faded "
            "from the ledger. The door was sealed. Four students had permission to enter. "
            "Who made the bell ring again, and how?";

        chime_case.rules_text =
            "Case Rules:\n"
            "1. Exactly one of the four students acted alone.\n"
            "2. Only someone physically inside the tower at midnight could operate the bell.\n"
            "3. Tower records and magical signatures in this case are reliable.\n"
            "4. Attunements cannot be borrowed or imitated.\n"
            "5. A student's spoken statement can be mistaken or deceptive (even if innocent).\n"
            "6. All magic needed to solve the case is explained on the evidence cards.";

        chime_case.glossary_text =
            "Glossary:\n"
            "- Occupancy strip: Tracks the personal pass ID of anyone inside the sealed tower.\n"
            "- Metal attunement: Each student's permanent silver or copper imprint.\n"
            "- Voice seal: Fixed enrolment vocal pitch (LOW or HIGH), independent of sung notes.\n"
            "- Reverse stroke: A bell strike that erases the selected scholarship name.";

        /* Locations */
        chime_case.location_count = 3;
        chime_case.locations[0] = (Location){
            "L01", "Bell tower",
            "The sealed belfry where the midnight scholarship chime rang thirteen times."
        };
        chime_case.locations[1] = (Location){
            "L02", "Archive",
            "Academy records vault holding pass logs, attunement ledgers, and registrar drawers."
        };
        chime_case.locations[2] = (Location){
            "L03", "Choir room",
            "Rehearsal chamber with voice seal rosters and academy performance photographs."
        };

        /* Data-driven location actions */
        chime_case.location_action_count = 1;
        chime_case.location_actions[0] = (LocationAction){
            "ACT_ARCHIVE_DRAWER",
            1, /* Archive */
            "Inspect the secondary registrar drawer",
            "You slide open the brass secondary drawer beneath the main ledgers and uncover a stamped backup certificate."
        };

        /* Suspects: 0=Mira, 1=Dev, 2=Isha, 3=Kabir */
        chime_case.suspect_count = 4;
        chime_case.suspects[0] = (Suspect){
            "S01", "Mira", "Bell apprentice",
            "\"I heard a low note after the twelfth. The bell is supposed to go silent.\"",
            "Maintained the belfry clockwork for two winters; passed over for senior apprentice.",
            "Claims she left pass #17 on a bench and fetched lantern oil in the courtyard.",
            "D_MIRA_ROOT"
        };
        chime_case.suspects[1] = (Suspect){
            "S02", "Dev", "Choir lead",
            "\"Yes, the red scarf is mine. I lost it during rehearsal.\"",
            "Star vocalist and scholarship frontrunner; known for late rehearsals.",
            "Insists he never entered the Bell tower after 18:20 afternoon rehearsal.",
            "D_DEV_ROOT"
        };
        chime_case.suspects[2] = (Suspect){
            "S03", "Isha", "Student editor",
            "\"Everyone keeps asking who wanted to win. Did anybody read the contract?\"",
            "Investigative chronicler for the academy paper; researches past scholarship winners.",
            "Admits holding pass #31, but insists a choir singer could spoof a low note.",
            "D_ISHA_ROOT"
        };
        chime_case.suspects[3] = (Suspect){
            "S04", "Kabir", "Night archivist",
            "\"I issued the entry passes. A pass alone doesn't tell you who used it.\"",
            "Controls the archive vaults and pass logs; quietly struggling with academy debts.",
            "Claims pass #48 stayed outside and insists his attunement is Copper.",
            "D_KABIR_ROOT"
        };

        /* Evidence C01-C10 */
        chime_case.evidence_count = 10;
        chime_case.evidence[0] = (Evidence){
            "C01", 0, "Midnight seal",
            "The tower sealed at 23:58 and reopened at 00:02. Its occupancy strip shows "
            "17, 24 and 31 throughout. No other person was inside.",
            false, false, NULL, NULL
        };
        chime_case.evidence[1] = (Evidence){
            "C02", 1, "Personal pass register",
            "The tower tracks the owner, even when the pass is left behind. "
            "Mira 17 | Dev 24 | Isha 31 | Kabir 48.",
            false, false, NULL, NULL
        };
        chime_case.evidence[2] = (Evidence){
            "C03", 0, "Clapper imprint",
            "The extra strike left a silver crescent. The bell copies the operator's "
            "own metal attunement at the instant of use.",
            false, false, NULL, NULL
        };
        chime_case.evidence[3] = (Evidence){
            "C04", 1, "Metal register",
            "Silver -- Kabir, Isha, Dev. Copper -- Mira. Each person has one permanent attunement.",
            false, false, NULL, NULL
        };
        chime_case.evidence[4] = (Evidence){
            "C05", 0, "Thirteenth stroke",
            "The recording reads LOW / REVERSE. A reverse stroke erases the selected name. "
            "LOW is the operator's permanent voice seal, independent of the note they sing.",
            false, false, NULL, NULL
        };
        chime_case.evidence[5] = (Evidence){
            "C06", 2, "Voice seal roster",
            "Low -- Mira, Kabir, Isha. High -- Dev. These seals are fixed at enrolment.",
            false, false, NULL, NULL
        };
        chime_case.evidence[6] = (Evidence){
            "C07", 1, "Backup tuning certificate",
            "The four students have either high or low seals. Dev is the only high seal. "
            "The certificate carries the registrar's stamp.",
            false, true, "ACT_ARCHIVE_DRAWER",
            "That record is hidden in the Archive's secondary registrar drawer. Search the Archive first."
        };
        chime_case.evidence[7] = (Evidence){
            "C08", 0, "Torn red scarf",
            "A strip of fabric marked DEV hangs from the lever. The tear has no timestamp.",
            false, false, NULL, NULL
        };
        chime_case.evidence[8] = (Evidence){
            "C09", 2, "Rehearsal photograph",
            "At 18:20 the same torn strip was already on the lever. The photograph shows "
            "its distinctive white repair stitch.",
            false, false, NULL, NULL
        };
        chime_case.evidence[9] = (Evidence){
            "C10", 1, "Opened award letter",
            "\"Isha, your name was drawn. The winner must surrender their voice to the tower "
            "for seven years.\" Isha struck the bell in reverse to erase her own name.",
            true, false, NULL, NULL
        };

        /* Relationship labels */
        chime_case.relation_count = 4;
        chime_case.relation_labels[0] = "places inside";
        chime_case.relation_labels[1] = "matches metal";
        chime_case.relation_labels[2] = "matches pitch";
        chime_case.relation_labels[3] = "explains away";

        /* Validation Rules A-E */
        chime_case.link_rule_count = 5;

        chime_case.link_rules[0] = (LinkRule){
            "A", "C01", "C02", "places inside",
            true, true, make_set_3(0, 1, 2),
            "tower occupancy",
            "Mira, Dev, and Isha were physically inside the tower at midnight.",
            "who was physically inside the tower at midnight"
        };

        chime_case.link_rules[1] = (LinkRule){
            "B", "C03", "C04", "matches metal",
            true, true, make_set_3(1, 2, 3),
            "metal attunement",
            "Dev, Isha, and Kabir have silver attunements matching the clapper imprint.",
            "whose metal attunement matches the silver crescent"
        };

        chime_case.link_rules[2] = (LinkRule){
            "C", "C05", "C06", "matches pitch",
            true, true, make_set_3(0, 2, 3),
            "voice pitch",
            "Mira, Isha, and Kabir have LOW voice seals matching the thirteenth stroke.",
            "whose voice seal matches the LOW thirteenth stroke"
        };

        chime_case.link_rules[3] = (LinkRule){
            "D", "C05", "C07", "matches pitch",
            true, true, make_set_3(0, 2, 3),
            "voice pitch (backup)",
            "Backup certificate confirms Dev is HIGH, leaving Mira, Isha, and Kabir as LOW seals.",
            "whose voice seal matches the LOW thirteenth stroke"
        };

        chime_case.link_rules[4] = (LinkRule){
            "E", "C08", "C09", "explains away",
            false, false, make_set_all_4(),
            "scarf timeline",
            "The scarf was already on the lever at 18:20. It cannot identify the operator and does not clear Dev.",
            NULL
        };

        /* Method choices */
        chime_case.method_count = 3;
        chime_case.methods[0] = (MethodChoice){
            "M01", "reverse strike",
            "Strike the midnight bell in reverse to erase the drawn scholarship name.",
            true
        };
        chime_case.methods[1] = (MethodChoice){
            "M02", "torn ledger page",
            "Physically tear the winning name out of the scholarship ledger.",
            false
        };
        chime_case.methods[2] = (MethodChoice){
            "M03", "forged entry pass",
            "Use another student's entry pass to bypass the midnight tower seal.",
            false
        };

        /* Non-spoiling pair hints */
        chime_case.pair_hint_count = 2;
        chime_case.pair_hints[0] = (PairHint){
            "C08", "C02", NULL,
            "The fibres tell you who owns the scarf. Can you date when it snagged?"
        };
        chime_case.pair_hints[1] = (PairHint){
            "C08", "C01", NULL,
            "The scarf is in the tower, but does it tell you when it got caught on the lever?"
        };

        /* Dialogue Decision Trees (22 nodes across 4 suspects) */
        chime_case.dialogue_node_count = 22;

        /* --- MIRA (0..5) --- */
        chime_case.dialogue_nodes[0] = (DialogueNode){
            "D_MIRA_ROOT", "S01",
            "\"I maintain the midnight bell every night. Ask quickly -- the Headmaster wants the clockwork inspected before dawn.\"",
            NULL, false,
            {
                {"Where were you between 23:55 and 00:05?", "D_MIRA_ALIBI", DCOND_NONE, NULL, NULL},
                {"Why did people say you resented the scholarship committee?", "D_MIRA_MOTIVE", DCOND_NONE, NULL, NULL},
                {"You mentioned hearing a low note. How does a reverse stroke work?", "D_MIRA_STROKE",
                 DCOND_EVIDENCE_DISCOVERED, "C05", "Inspect the Thirteenth stroke recording (C05) first."},
                {"What else did you notice from behind the bell frame?", "D_MIRA_FOLLOWUP",
                 DCOND_CONTRADICTION_FOUND, "K01", "Confront Mira about her pass alibi first."}
            },
            4
        };
        chime_case.dialogue_nodes[1] = (DialogueNode){
            "D_MIRA_ALIBI", "S01",
            "\"I left my pass #17 on the lower belfry bench at 23:30 and stepped out into the courtyard for lantern oil. Everyone knows an unattended pass stops tracking you!\"",
            "Mira claims leaving pass #17 on a bench kept her out of the midnight occupancy log.", false,
            {{"Return to Mira's questions", "D_MIRA_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[2] = (DialogueNode){
            "D_MIRA_MOTIVE", "S01",
            "\"I oiled those gears for two winters while choir favourites took all the stipends. I thought about jamming the latch to delay the draw -- I swear I never pulled a reverse strike!\"",
            "Mira admits resentment toward scholarship favourites and considered sabotaging the latch.", false,
            {{"Return to Mira's questions", "D_MIRA_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[3] = (DialogueNode){
            "D_MIRA_STROKE", "S01",
            "\"The bell reads the operator's permanent enrolment voice seal -- not whatever note they sing. You can't fake a seal.\"",
            "Mira confirms voice seals are read permanently from the operator's enrolment mark.", false,
            {{"Return to Mira's questions", "D_MIRA_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[4] = (DialogueNode){
            "D_MIRA_CONFESS", "S01",
            "\"Alright! The register tracks the owner, not the badge. I DID sneak up behind the bell frame at 23:57 to jam the latch, then froze when someone in a dark cloak pulled the reverse lever in silence!\"",
            "Confronted with C02, Mira admits being inside and witnessing a cloaked figure pull the lever.", true,
            {
                {"Did the cloaked figure snag Dev's red scarf on the lever?", "D_MIRA_FOLLOWUP", DCOND_NONE, NULL, NULL},
                {"Ask another question", "D_MIRA_ROOT", DCOND_NONE, NULL, NULL}
            },
            2
        };
        chime_case.dialogue_nodes[5] = (DialogueNode){
            "D_MIRA_FOLLOWUP", "S01",
            "\"No! That red strip was already tangled around the iron handle when I climbed up at 23:55. Whoever struck the bell gripped well above the torn cloth.\"",
            "Mira testifies the red scarf was already snagged on the lever before 23:55.", false,
            {{"Return to Mira's statement", "D_MIRA_CONFESS", DCOND_NONE, NULL, NULL}}, 1
        };

        /* --- DEV (6..11) --- */
        chime_case.dialogue_nodes[6] = (DialogueNode){
            "D_DEV_ROOT", "S02",
            "\"Everyone's staring at my scarf on that lever. Ask whatever you like -- I didn't erase anyone's name.\"",
            NULL, false,
            {
                {"Were you inside the Bell tower during the midnight seal?", "D_DEV_ALIBI", DCOND_NONE, NULL, NULL},
                {"How did your red scarf end up hanging from the lever?", "D_DEV_SCARF", DCOND_NONE, NULL, NULL},
                {"Is there any record showing the tower earlier in the day?", "D_DEV_PHOTO",
                 DCOND_EVIDENCE_DISCOVERED, "C08", "Inspect the Torn red scarf (C08) first."},
                {"Why did you really sneak into the tower at midnight?", "D_DEV_FOLLOWUP",
                 DCOND_CONTRADICTION_FOUND, "K02", "Confront Dev about his midnight alibi first."}
            },
            4
        };
        chime_case.dialogue_nodes[7] = (DialogueNode){
            "D_DEV_ALIBI", "S02",
            "\"I haven't set foot inside the Bell tower since 18:20 afternoon rehearsal! Check the midnight seal yourself -- pass #24 wasn't anywhere near the tower at midnight.\"",
            "Dev claims pass #24 was never inside the Bell tower between 23:58 and 00:02.", false,
            {{"Return to Dev's questions", "D_DEV_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[8] = (DialogueNode){
            "D_DEV_SCARF", "S02",
            "\"It snagged during rehearsal, or someone planted it to frame me! I was expected to win -- why would I erase a name?\"",
            NULL, false,
            {{"Return to Dev's questions", "D_DEV_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[9] = (DialogueNode){
            "D_DEV_PHOTO", "S02",
            "\"Wait -- yes! A rehearsal photograph was pinned in the Choir room around 18:20 with the tower lever visible in the background. Check the Choir room!\"",
            "Dev points you toward a 18:20 rehearsal photograph in the Choir room.", false,
            {{"Return to Dev's questions", "D_DEV_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[10] = (DialogueNode){
            "D_DEV_CONFESS", "S02",
            "\"Fine -- #24 was on the seal. An unsigned note asked me to meet at the belfry stairs at 23:56. Nobody showed up, the door locked me in, and I waited on the lower landing until 00:02.\"",
            "Confronted with C01, Dev admits entering at 23:56 due to an anonymous lure note.", true,
            {
                {"Who could have written that anonymous note?", "D_DEV_FOLLOWUP", DCOND_NONE, NULL, NULL},
                {"Ask another question", "D_DEV_ROOT", DCOND_NONE, NULL, NULL}
            },
            2
        };
        chime_case.dialogue_nodes[11] = (DialogueNode){
            "D_DEV_FOLLOWUP", "S02",
            "\"The note was written in student-press ink -- the kind Isha keeps in the editing office. And check the Choir room photo (C09); my scarf tore hours before midnight.\"",
            "Dev notes the lure used student-press ink and reiterates his scarf tore at 18:20.", false,
            {{"Return to Dev's statement", "D_DEV_CONFESS", DCOND_NONE, NULL, NULL}}, 1
        };

        /* --- KABIR (12..17) --- */
        chime_case.dialogue_nodes[12] = (DialogueNode){
            "D_KABIR_ROOT", "S04",
            "\"I keep the night archive and issue entry passes. People blame the clerk whenever records go missing, so ask carefully.\"",
            NULL, false,
            {
                {"Could you have entered the tower or left a silver mark?", "D_KABIR_ALIBI", DCOND_NONE, NULL, NULL},
                {"Why were the Archive cabinets unlocked past curfew?", "D_KABIR_CURFEW", DCOND_NONE, NULL, NULL},
                {"Are there duplicate voice-seal records outside the Choir room?", "D_KABIR_BACKUP",
                 DCOND_EVIDENCE_DISCOVERED, "C06", "Inspect the Voice seal roster (C06) first."},
                {"What were you looking for in the Archive tonight?", "D_KABIR_FOLLOWUP",
                 DCOND_CONTRADICTION_FOUND, "K03", "Confront Kabir about his attunement claim first."}
            },
            4
        };
        chime_case.dialogue_nodes[13] = (DialogueNode){
            "D_KABIR_ALIBI", "S04",
            "\"Pass #48 never entered the tower. Besides, my attunement is Copper -- just like Mira's -- so I couldn't leave a silver crescent on a clapper even if I tried.\"",
            "Kabir insists his permanent metal attunement is Copper, not Silver.", false,
            {{"Return to Kabir's questions", "D_KABIR_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[14] = (DialogueNode){
            "D_KABIR_CURFEW", "S04",
            "\"I was filing late endowment binders. Issuing passes doesn't mean I pulled any rope.\"",
            NULL, false,
            {{"Return to Kabir's questions", "D_KABIR_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[15] = (DialogueNode){
            "D_KABIR_BACKUP", "S04",
            "\"Yes -- the registrar keeps a stamped backup tuning certificate inside the Archive's secondary registrar drawer.\"",
            "Kabir reveals a backup tuning certificate sits in the Archive's secondary registrar drawer.", false,
            {{"Return to Kabir's questions", "D_KABIR_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[16] = (DialogueNode){
            "D_KABIR_CONFESS", "S04",
            "\"Alright, I lied about being Copper! I'm Silver in the Metal register, and with my debts I panicked you'd blame me. I only broke curfew to sneak a look at the Founder's contract.\"",
            "Confronted with C04, Kabir admits lying about Copper out of panic over his debts.", true,
            {
                {"Did anyone else tamper with the Archive drawers tonight?", "D_KABIR_FOLLOWUP", DCOND_NONE, NULL, NULL},
                {"Ask another question", "D_KABIR_ROOT", DCOND_NONE, NULL, NULL}
            },
            2
        };
        chime_case.dialogue_nodes[17] = (DialogueNode){
            "D_KABIR_FOLLOWUP", "S04",
            "\"Isha asked me for old endowment ledgers last week -- and tonight I noticed the Archive's secondary registrar drawer left ajar. Check that drawer if you haven't yet.\"",
            "Kabir saw Isha researching past endowments and noticed the Archive's secondary drawer ajar.", false,
            {{"Return to Kabir's statement", "D_KABIR_CONFESS", DCOND_NONE, NULL, NULL}}, 1
        };

        /* --- ISHA (18..21) --- */
        chime_case.dialogue_nodes[18] = (DialogueNode){
            "D_ISHA_ROOT", "S03",
            "\"Everyone keeps asking who wanted to win the Founder's Scholarship. Did anybody actually read the contract?\"",
            NULL, false,
            {
                {"What is hidden in the scholarship contract?", "D_ISHA_CONTRACT", DCOND_NONE, NULL, NULL},
                {"You had pass #31 inside the tower. What did you see?", "D_ISHA_ALIBI", DCOND_NONE, NULL, NULL},
                {"How did the thirteenth stroke produce a LOW recording?", "D_ISHA_PITCH_CLAIM",
                 DCOND_EVIDENCE_DISCOVERED, "C05", "Inspect the Thirteenth stroke recording (C05) first."},
                {"Why suggest someone sang a low note to fake the recording?", "D_ISHA_FOLLOWUP",
                 DCOND_CONTRADICTION_FOUND, "K04", "Confront Isha with the Thirteenth stroke rules first."}
            },
            4
        };
        chime_case.dialogue_nodes[19] = (DialogueNode){
            "D_ISHA_CONTRACT", "S03",
            "\"I edit the academy chronicle. Past 'winners' stopped speaking in public for years. Draw your own conclusions about why someone might dread winning.\"",
            "Isha hints that winning the scholarship carries a harsh hidden cost.", false,
            {{"Return to Isha's questions", "D_ISHA_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[20] = (DialogueNode){
            "D_ISHA_ALIBI", "S03",
            "\"Yes, #31 was inside. Standing in a dim belfry doesn't make me the operator -- look at Dev's scarf on the lever.\"",
            NULL, false,
            {{"Return to Isha's questions", "D_ISHA_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };
        chime_case.dialogue_nodes[21] = (DialogueNode){
            "D_ISHA_PITCH_CLAIM", "S03",
            "\"Simple acoustics: a trained singer like Dev could hum a low note during the thirteenth strike and trick the bell into recording LOW!\"",
            "Isha claims Dev could spoof a LOW recording simply by singing a low note.", false,
            {{"Return to Isha's questions", "D_ISHA_ROOT", DCOND_NONE, NULL, NULL}}, 1
        };

        /* Add 2 confrontation/follow-up nodes for Isha -> total 24 nodes */
        chime_case.dialogue_node_count = 24;
        chime_case.dialogue_nodes[22] = (DialogueNode){
            "D_ISHA_GUARDED", "S03",
            "\"So you read the recording rules carefully -- LOW comes from the operator's fixed voice seal, not a sung note. Even so, suspicion isn't proof.\"",
            "Confronted with C05, Isha drops her singing-spoof claim and turns guarded.", true,
            {
                {"You seem remarkably calm for someone inside the tower.", "D_ISHA_FOLLOWUP", DCOND_NONE, NULL, NULL},
                {"Ask another question", "D_ISHA_ROOT", DCOND_NONE, NULL, NULL}
            },
            2
        };
        chime_case.dialogue_nodes[23] = (DialogueNode){
            "D_ISHA_FOLLOWUP", "S03",
            "\"If you can connect occupancy, metal attunement, and voice seal together on your board, then make your accusation.\"",
            NULL, false,
            {{"Return to Isha's statement", "D_ISHA_GUARDED", DCOND_NONE, NULL, NULL}}, 1
        };

        /* 4 Meaningful Contradictions across all 4 suspects */
        chime_case.contradiction_count = 4;
        chime_case.contradictions[0] = (ContradictionRule){
            "K01", "S01", "D_MIRA_ALIBI",
            "Mira claimed leaving pass #17 on a bench kept her out of the occupancy log.",
            "C02", "D_MIRA_CONFESS",
            "C02 proves the tower tracks the owner even when a pass is left behind. Mira admits sneaking inside and witnessing a cloaked figure pull the lever without touching Dev's scarf."
        };
        chime_case.contradictions[1] = (ContradictionRule){
            "K02", "S02", "D_DEV_ALIBI",
            "Dev insisted pass #24 was never inside the Bell tower at midnight.",
            "C01", "D_DEV_CONFESS",
            "C01 lists pass #24 inside during 23:58-00:02. Dev admits entering after receiving an anonymous note written in student-press ink."
        };
        chime_case.contradictions[2] = (ContradictionRule){
            "K03", "S04", "D_KABIR_ALIBI",
            "Kabir claimed his metal attunement is Copper rather than Silver.",
            "C04", "D_KABIR_CONFESS",
            "C04 records Kabir as Silver. Kabir confesses he panicked due to debts and noticed the Archive's secondary registrar drawer left ajar."
        };
        chime_case.contradictions[3] = (ContradictionRule){
            "K04", "S03", "D_ISHA_PITCH_CLAIM",
            "Isha claimed someone could spoof a LOW recording just by singing a low note.",
            "C05", "D_ISHA_GUARDED",
            "C05 states LOW is the operator's permanent voice seal, independent of any note sung."
        };

        /* Non-spoiling case hints */
        chime_case.hint_count = 4;
        chime_case.hints[0] = (CaseHint){
            "A",
            "Compare the Bell tower midnight occupancy numbers (C01) against the Archive's pass register (C02)."
        };
        chime_case.hints[1] = (CaseHint){
            "B",
            "Check what physical imprint the clapper left (C03) and match it to the Metal register (C04)."
        };
        chime_case.hints[2] = (CaseHint){
            "C",
            "Examine the Thirteenth stroke recording (C05) and pair it with a Voice seal record (Choir room C06, or search the Archive's secondary drawer for C07)."
        };
        chime_case.hints[3] = (CaseHint){
            "E",
            "Before trusting the Torn red scarf (C08), check the Choir room (C09) to see when it actually tore."
        };

        /* Proof requirement expression in postfix */
        chime_case.postfix_proof_expr = "A B AND C D OR AND";
        chime_case.epilogue_evidence_id = "C10";
        chime_case.solved_walkthrough =
            "Deduction Walkthrough:\n"
            "1. Link A (C01 + C02): Occupancy IDs 17, 24, 31 prove Mira, Dev, and Isha were inside.\n"
            "2. Link B (C03 + C04): The silver clapper imprint narrows the operator to Dev, Isha, or Kabir.\n"
            "3. Link C (C05 + C06) or Link D (C05 + C07): The LOW voice seal narrows to Mira, Isha, or Kabir.\n"
            "4. Intersecting (A AND B AND (C OR D)) leaves only Isha.\n"
            "5. Link E (C08 + C09) explains away Dev's scarf as pre-existing from 18:20.\n"
            "6. Contradictions K01-K04 reveal innocent secrets (Mira, Dev, Kabir) and Isha's deflection.\n"
            "7. Method: C05 records LOW / REVERSE -- a reverse strike erased Isha's own name from the ledger\n"
            "   so she would not have to surrender her voice for seven years.";
        chime_case.owned_pool = NULL;

        initialized = true;
    }

    return &chime_case;
}
