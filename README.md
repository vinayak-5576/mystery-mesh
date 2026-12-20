# MysteryMesh — Interactive DSA Mystery Solver

**Milestone 5D: Interactive DSA Visualisation Laboratory, Counterfactual What-if Sandbox & Presentation Mode**

MysteryMesh runs as both a **standalone console application** (`mysterymesh.exe`) and a **local web application** served by CivetWeb (`http://127.0.0.1:8080`) backed by the same pure-C deduction, graph, and trace engine.

> Note: `MysteryMesh_Plan.md` is preserved untouched as the master design brief.

---

## Project Structure

```text
dsa/
├── Makefile                  # Build, unit test, HTTP test, console & server targets
├── MysteryMesh_Plan.md       # Original design & implementation brief (unmodified)
├── FACULTY_DEMO.md           # 5-minute viva demonstration script mapping UI -> C functions
├── cases/
│   └── chime.json            # Private JSON definition for Case 01 (outside web root)
├── vendor/
│   ├── cjson/                # cJSON v1.7.18 (MIT License)
│   └── civetweb/             # CivetWeb v1.16 (MIT License)
├── src/
│   ├── core/                 # Pure C engine (no terminal I/O or HTTP dependencies)
│   │   ├── case_model.h/.c   # Generic Case schema, string pool & strict validator
│   │   ├── case_chime.h/.c   # Compiled fixture preserved for equivalence testing
│   │   ├── case_loader.h/.c  # Strict cJSON-to-Case loader & cleanup
│   │   ├── hash.h/.c         # Double-hashing ID table with dynamic prime sizing
│   │   ├── stack.h/.c        # Bounded investigation history stack (undo)
│   │   ├── expression.h/.c   # Postfix-to-binary-expression-tree, build & postorder traces
│   │   ├── deduction.h/.c    # Candidate set intersection & verdict validation
│   │   ├── graph.h/.c        # Dynamic undirected adjacency-list graph
│   │   ├── queue.h/.c        # Manual circular array queue
│   │   ├── bfs.h/.c          # BFS shortest path & circular queue slot snapshots
│   │   ├── dfs.h/.c          # Recursive DFS & connected components analysis
│   │   ├── dialogue.h/.c     # Dialogue decision trees & contradiction detection
│   │   ├── hypothesis.h/.c   # Singly linked list for unverified player hypotheses
│   │   ├── stats.h/.c        # Investigation statistics & deterministic scoring
│   │   └── game.h/.c         # GameState session API, Modes & What-if Analysis
│   ├── cli/
│   │   └── main.c            # Submenu-driven console interface
│   └── web/
│       ├── server.h/.c       # CivetWeb localhost server + mutex-synchronized session
│       ├── routes.h/.c       # REST API routing, validation & mode enforcement
│       └── json_response.h/.c# Structured cJSON payload builders (full DSA Lab traces)
├── public/                   # Offline dark-academia frontend served by CivetWeb
│   ├── index.html            # SPA screens, workspace shell, SVG symbols & modals
│   ├── css/                  # Stylesheets including board.css, resolution.css & dsa-lab.css
│   ├── js/                   # Modular ES modules including dsa-lab.js, dsa-player.js,
│   │                         # dsa-graphs.js, dsa-structures.js & whatif.js
│   └── assets/               # Local WOFF2 fonts, WAV chimes, 9 illustrations & Cytoscape.js v3.30.4 (MIT)
├── screenshots/
│   ├── milestone-5b/         # Location, interrogation & notebook screenshots
│   ├── milestone-5c/         # Evidence Board, Final Accusation, Epilogue & Performance Report
│   └── milestone-5d/         # DSA Lab modules, What-if Sandbox, Presentation & mobile verification
├── tests/
│   ├── fixtures/
│   │   └── missing_sheet.json# Second tiny fixture for generic loader/engine tests
│   ├── test_main.c           # C unit test suite
│   └── test_http_api.py      # Automated live HTTP API integration test script
└── Docs: README.md, ARCHITECTURE.md, DSA_IMPLEMENTATION.md, STORY_BIBLE.md,
          GAMEPLAY_WALKTHROUGH.md, API_REFERENCE.md, CASE_SCHEMA.md,
          FRONTEND_HANDOFF.md, UI_DESIGN_SYSTEM.md, FACULTY_DEMO.md, PROGRESS.md
```

---

## Windows Build and Run Commands

Tested on **MinGW.org GCC 6.3.0** (`C:\MinGW\bin\gcc.exe`) with `mingw32-make.exe` and Winsock (`-lws2_32`).

```powershell
# 1. Build console app, unit test runner, and HTTP server, then run C unit tests
mingw32-make clean
mingw32-make all

# 2. Run C unit tests only
mingw32-make test

# 3. Run live HTTP server + API integration tests (starts & stops test server on 127.0.0.1:8089)
mingw32-make test-http

# 4. Run the standalone console game
mingw32-make run

# 5. Start the local web server & open http://127.0.0.1:8080 in your browser
mingw32-make server
# (Optional flags: .\build\mysterymesh_server.exe --port 8080 --cases cases)
```
