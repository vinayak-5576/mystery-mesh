import json
import subprocess
import sys
import time
import urllib.error
import urllib.request

PORT = 8089
BASE_URL = f"http://127.0.0.1:{PORT}"


def req(method, path, body=None):
    url = BASE_URL + path
    data = None
    headers = {}
    if body is not None:
        data = json.dumps(body).encode("utf-8")
        headers["Content-Type"] = "application/json"
    r = urllib.request.Request(url, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(r, timeout=5) as resp:
            return resp.status, json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read().decode("utf-8"))


def raw_req(method, path, raw_bytes):
    url = BASE_URL + path
    r = urllib.request.Request(
        url, data=raw_bytes, headers={"Content-Type": "application/json"}, method=method
    )
    try:
        with urllib.request.urlopen(r, timeout=5) as resp:
            return resp.status, json.loads(resp.read().decode("utf-8"))
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read().decode("utf-8"))


def wait_for_server():
    for _ in range(30):
        try:
            st, payload = req("GET", "/api/health")
            if st == 200 and payload.get("ok"):
                return
        except Exception:
            time.sleep(0.1)
    raise RuntimeError("Server did not become healthy in time")


def run_tests():
    # 1. Health & Case catalog (must NOT expose private rules/epilogue)
    st, p = req("GET", "/api/health")
    assert st == 200 and p["ok"] and p["data"]["active_case_id"] == "CASE01"

    st, p = req("GET", "/api/cases")
    assert st == 200 and len(p["data"]) >= 1
    c0 = p["data"][0]
    assert c0["id"] == "CASE01"
    assert "link_rules" not in c0 and "solved_walkthrough" not in c0 and "postfix_proof_expr" not in c0

    # 2. Case start + invalid case
    st, p = req("POST", "/api/case/start", {"case_id": "DOES_NOT_EXIST"})
    assert st == 404 and not p["ok"]
    st, p = req("POST", "/api/case/start", {"case_id": "CASE01"})
    assert st == 200 and p["data"]["case_id"] == "CASE01"

    # 3. Invalid HTTP methods, unknown routes, malformed JSON
    st, p = req("GET", "/api/does-not-exist")
    assert st == 404
    st, p = req("POST", "/api/health", {})
    assert st == 405
    st, p = raw_req("POST", "/api/mode", b"{bad json")
    assert st == 400

    # 4. Player Mode spoiler prevention
    st, p = req("GET", "/api/state")
    assert st == 200 and p["data"]["mode"] == "player"
    assert "candidates" not in p["data"] and "candidate_count" not in p["data"]
    for m in p["data"]["methods"]:
        assert "is_correct" not in m

    st, p = req("GET", "/api/suspects")
    assert st == 200 and len(p["data"]) == 4
    for s in p["data"]:
        assert "consistent" not in s
        assert "alibi_summary" not in s  # Hidden before suspect is interviewed!

    # DSA Lab endpoints must be 403 in Player Mode
    for method, path, body in [
        ("POST", "/api/graph/bfs", {"source_id": "C03", "destination_id": "S02"}),
        ("POST", "/api/graph/dfs", {"start_id": "INCIDENT"}),
        ("GET", "/api/graph/components", None),
        ("GET", "/api/dsa/hash", None),
        ("GET", "/api/dsa/stack", None),
        ("GET", "/api/dsa/expression-tree", None),
        ("GET", "/api/dsa/candidates", None),
        ("GET", "/api/dsa/adjacency", None),
    ]:
        st, p = req(method, path, body)
        assert st == 403 and p["error"]["code"] == "FORBIDDEN_IN_PLAYER_MODE", f"Expected 403 for {path}"

    # 5. Hidden evidence access (C07 locked, C10 sealed, unseen text hidden)
    st, p = req("GET", "/api/locations")
    assert st == 200
    all_stub_ids = [ev["id"] for loc in p["data"] for ev in loc["evidence"]]
    assert "C07" not in all_stub_ids and "C10" not in all_stub_ids
    for loc in p["data"]:
        for ev in loc["evidence"]:
            assert "text" not in ev

    st, p = req("POST", "/api/evidence/inspect", {"evidence_id": "C07"})
    assert st == 403 and p["error"]["code"] == "EVIDENCE_LOCKED"
    st, p = req("POST", "/api/evidence/inspect", {"evidence_id": "C10"})
    assert st == 403 and p["error"]["code"] == "EPILOGUE_SEALED"
    st, p = req("POST", "/api/evidence/inspect", {"evidence_id": "X99"})
    assert st == 404

    # Unlock C07 via Archive drawer action
    st, p = req("POST", "/api/location/action", {"action_id": "ACT_ARCHIVE_DRAWER"})
    assert st == 200 and p["data"]["unlocked_evidence"][0]["id"] == "C07"
    st, p = req("GET", "/api/state")
    assert st == 200 and p["data"]["counts"]["actions_completed"] == 1

    # Inspect C01-C09
    for cid in ["C01", "C02", "C03", "C04", "C05", "C06", "C07", "C08", "C09"]:
        st, p = req("POST", "/api/evidence/inspect", {"evidence_id": cid})
        assert st == 200 and p["data"]["evidence"]["id"] == cid
        assert "hash_trace" not in p["data"]  # Hidden in Player Mode!

    st, p = req("GET", "/api/evidence/collected")
    assert st == 200 and len(p["data"]) == 9

    # 6. Interrogation & Contradictions (K01-K04)
    st, p = req("POST", "/api/interrogation/start", {"suspect_id": "S01"})
    assert st == 200 and p["data"]["node_id"] == "D_MIRA_ROOT"
    st, p_susp = req("GET", "/api/suspects")
    s_map = {s["id"]: s for s in p_susp["data"]}
    assert s_map["S01"]["interviewed"] and "alibi_summary" in s_map["S01"]
    assert not s_map["S02"]["interviewed"] and "alibi_summary" not in s_map["S02"]
    st, p = req("POST", "/api/interrogation/choose", {"node_id": "D_MIRA_ROOT", "choice_index": 3})
    assert st == 403 and p["error"]["code"] == "CHOICE_LOCKED"

    # Ask Mira alibi -> present C02 -> K01
    st, p = req("POST", "/api/interrogation/choose", {"node_id": "D_MIRA_ROOT", "choice_index": 0})
    assert st == 200 and p["data"]["node_id"] == "D_MIRA_ALIBI"
    st, p = req("POST", "/api/interrogation/present", {"suspect_id": "S01", "node_id": "D_MIRA_ALIBI", "evidence_id": "C02"})
    assert st == 200 and p["data"]["matched"] and p["data"]["contradiction_id"] == "K01"

    # Dev K02, Kabir K03, Isha K04
    req("POST", "/api/interrogation/start", {"suspect_id": "S02"})
    req("POST", "/api/interrogation/choose", {"node_id": "D_DEV_ROOT", "choice_index": 0})
    st, p = req("POST", "/api/interrogation/present", {"suspect_id": "S02", "node_id": "D_DEV_ALIBI", "evidence_id": "C01"})
    assert st == 200 and p["data"]["matched"] and p["data"]["contradiction_id"] == "K02"

    req("POST", "/api/interrogation/start", {"suspect_id": "S04"})
    req("POST", "/api/interrogation/choose", {"node_id": "D_KABIR_ROOT", "choice_index": 0})
    st, p = req("POST", "/api/interrogation/present", {"suspect_id": "S04", "node_id": "D_KABIR_ALIBI", "evidence_id": "C04"})
    assert st == 200 and p["data"]["matched"] and p["data"]["contradiction_id"] == "K03"

    req("POST", "/api/interrogation/start", {"suspect_id": "S03"})
    req("POST", "/api/interrogation/choose", {"node_id": "D_ISHA_ROOT", "choice_index": 2})
    st, p = req("POST", "/api/interrogation/present", {"suspect_id": "S03", "node_id": "D_ISHA_PITCH_CLAIM", "evidence_id": "C05"})
    assert st == 200 and p["data"]["matched"] and p["data"]["contradiction_id"] == "K04"

    st, p = req("GET", "/api/contradictions")
    assert st == 200 and p["data"]["confirmed_count"] == 4

    # 7. Hypotheses (create, list, remove, isolation)
    st, p = req("POST", "/api/hypothesis/create", {"evidence_id": "C08", "suspect_id": "S02", "note": "Scarf test"})
    assert st == 200
    hid = p["data"]["id"]
    st, p = req("GET", "/api/hypotheses")
    assert st == 200 and len(p["data"]) == 1
    st, p = req("POST", "/api/hypothesis/remove", {"hypothesis_id": hid})
    assert st == 200 and p["data"]["removed"]
    req("POST", "/api/hypothesis/create", {"evidence_id": "C04", "suspect_id": "S04", "note": "Misleading Kabir note"})

    # 8. Evidence Board Connections, Undo, Graph & Hint
    req("POST", "/api/connection/create", {"evidence_a_id": "C01", "evidence_b_id": "C02", "relation": "places inside"})
    req("POST", "/api/connection/create", {"evidence_a_id": "C03", "evidence_b_id": "C04", "relation": "matches metal"})
    req("POST", "/api/connection/create", {"evidence_a_id": "C05", "evidence_b_id": "C06", "relation": "matches pitch"})
    req("POST", "/api/connection/create", {"evidence_a_id": "C08", "evidence_b_id": "C09", "relation": "explains away"})

    st, p = req("GET", "/api/connections")
    assert st == 200 and len(p["data"]["validated_links"]) == 3 and len(p["data"]["explained_misleading"]) == 1

    st, p = req("POST", "/api/undo", {})
    assert st == 200 and p["data"]["link_id"] == "E"
    req("POST", "/api/connection/create", {"evidence_a_id": "C08", "evidence_b_id": "C09", "relation": "explains away"})

    st, p = req("GET", "/api/graph")
    assert st == 200 and p["data"]["edge_count"] >= 14

    st, p = req("POST", "/api/hint", {})
    assert st == 200 and "hint" in p["data"]

    # 9. Accusation rejections & Primary Solution
    st, p = req("GET", "/api/resolution")
    assert st == 409 and p["error"]["code"] == "CASE_NOT_SOLVED"

    st, p = req("POST", "/api/accuse", {"suspect_id": "S03", "method_id": "M01", "cited_link_ids": ["A", "B"]})
    assert st == 200 and not p["data"]["solved"] and p["data"]["status"] == "INCOMPLETE_PROOF"

    st, p = req("POST", "/api/accuse", {"suspect_id": "S03", "method_id": "M01", "cited_link_ids": ["A", "B", "D"]})
    assert st == 403 and p["error"]["code"] == "UNVALIDATED_LINK"

    st, p = req("POST", "/api/accuse", {"suspect_id": "S03", "method_id": "M01", "cited_link_ids": ["A", "B", "C", "E"]})
    assert st == 200 and p["data"]["solved"] and p["data"]["epilogue"]["id"] == "C10"
    assert p["data"]["statistics"]["report"]["total_score"] > 0

    st, p = req("GET", "/api/resolution")
    assert st == 200 and p["data"]["solved"] and p["data"]["epilogue"]["id"] == "C10"
    assert p["data"]["suspect"]["id"] == "S03" and p["data"]["method"]["id"] == "M01"
    assert len(p["data"]["cited_links"]) == 4 and p["data"]["statistics"]["report"]["total_score"] > 0

    # Post-solve locks
    st, p = req("POST", "/api/undo", {})
    assert st == 409
    st, p = req("POST", "/api/interrogation/choose", {"node_id": "D_MIRA_ROOT", "choice_index": 0})
    assert st == 409

    # 10. What-if Analysis
    st, p = req("GET", "/api/whatif")
    assert st == 409
    st, p = req("POST", "/api/whatif/enter", {})
    assert st == 200 and p["data"]["whatif_active"]
    st, p = req("GET", "/api/whatif")
    assert st == 200 and p["data"]["whatif_active"] and len(p["data"]["links"]) == 5
    st, p = req("POST", "/api/whatif/remove", {"link_id": "C"})
    assert st == 200 and p["data"]["candidate_count"] == 2 and not p["data"]["proof_satisfied"]
    st, p = req("POST", "/api/whatif/restore", {"link_id": "D"})
    assert st == 200 and p["data"]["candidate_count"] == 1 and p["data"]["proof_satisfied"]
    st, p = req("POST", "/api/whatif/exit", {})
    assert st == 200 and not p["data"]["whatif_active"] and p["data"]["solved"]

    # 11. Switch to DSA Lab Mode & verify all DSA/Graph endpoints
    st, p = req("POST", "/api/mode", {"mode": "dsa_lab"})
    assert st == 200 and p["data"]["mode"] == "dsa_lab" and p["data"]["candidate_count"] == 1

    st, p = req("POST", "/api/graph/bfs", {"source_id": "C03", "destination_id": "S02"})
    assert st == 200 and p["data"]["found"] and p["data"]["path"] == ["C03", "C04", "S02"]
    assert p["data"]["queue_capacity"] == 15 and len(p["data"]["steps"]) > 0
    assert len(p["data"]["steps"][0]["queue_slots"]) == 15

    st, p = req("POST", "/api/graph/dfs", {"start_id": "INCIDENT"})
    assert st == 200 and len(p["data"]["visit_order"]) > 0

    st, p = req("GET", "/api/graph/components")
    assert st == 200 and p["data"]["component_count"] >= 2

    st, p = req("GET", "/api/dsa/hash?key=ACT_ARCHIVE_DRAWER")
    assert st == 200 and p["data"]["probe_trace"]["hit"]
    assert p["data"]["capacity"] == 59 and p["data"]["probe_trace"]["h1"] == 51 and p["data"]["probe_trace"]["h2"] == 55
    assert p["data"]["probe_trace"]["probe_sequence"] == [51, 47]
    assert len(p["data"]["collision_examples"]) >= 1
    st, p = req("GET", "/api/dsa/stack")
    assert st == 200 and p["data"]["size"] == 4
    st, p = req("GET", "/api/dsa/expression-tree")
    assert st == 200 and p["data"]["satisfied"] and len(p["data"]["build_steps"]) == 7
    st, p = req("GET", "/api/dsa/candidates")
    assert st == 200 and p["data"]["remaining_count"] == 1 and len(p["data"]["elimination_steps"]) == 4
    st, p = req("GET", "/api/dsa/adjacency")
    assert st == 200 and len(p["data"]) == 15
    st, p = req("GET", "/api/statistics")
    assert st == 200 and p["data"]["solved"]

    # 12. Reset & Backup Solution Route {A, B, D}
    st, p = req("POST", "/api/reset", {})
    assert st == 200 and not p["data"]["solved"]
    req("POST", "/api/location/action", {"action_id": "ACT_ARCHIVE_DRAWER"})
    for cid in ["C01", "C02", "C03", "C04", "C05", "C07"]:
        req("POST", "/api/evidence/inspect", {"evidence_id": cid})
    req("POST", "/api/connection/create", {"evidence_a_id": "C01", "evidence_b_id": "C02", "relation": "places inside"})
    req("POST", "/api/connection/create", {"evidence_a_id": "C03", "evidence_b_id": "C04", "relation": "matches metal"})
    req("POST", "/api/connection/create", {"evidence_a_id": "C05", "evidence_b_id": "C07", "relation": "matches pitch"})
    st, p = req("POST", "/api/accuse", {"suspect_id": "S03", "method_id": "M01", "cited_link_ids": ["A", "B", "D"]})
    assert st == 200 and p["data"]["solved"] and p["data"]["epilogue"]["id"] == "C10"

    print("ALL HTTP API INTEGRATION CHECKS PASSED!")


def main():
    proc = subprocess.Popen(
        ["./build/mysterymesh_server.exe", "--port", str(PORT), "--cases", "cases"],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    try:
        wait_for_server()
        run_tests()
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()


if __name__ == "__main__":
    main()
