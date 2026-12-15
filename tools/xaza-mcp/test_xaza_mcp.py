#!/usr/bin/env python3
"""End-to-end test: Claude-side MCP server <-> real plugin instance (XazaBridgeTest --serve).
Usage: python3 test_xaza_mcp.py <path to XazaBridgeTest>"""
import json
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
failures = 0


def check(ok, what):
    global failures
    print(("PASS  " if ok else "FAIL  ") + what)
    failures += 0 if ok else 1


def main(test_binary):
    home = tempfile.mkdtemp()
    env = dict(os.environ, HOME=home, USERPROFILE=home)
    server = [sys.executable, str(HERE / "xaza_mcp.py")]
    subprocess.run(server + ["--enable"], env=env, check=True, capture_output=True)
    plugin = subprocess.Popen([test_binary, "--serve", "90"], env=env)
    mcp = subprocess.Popen(server, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    next_id = [0]

    def rpc(method, params=None):
        next_id[0] += 1
        mcp.stdin.write(json.dumps({"jsonrpc": "2.0", "id": next_id[0], "method": method, "params": params or {}}) + "\n")
        mcp.stdin.flush()
        return json.loads(mcp.stdout.readline())

    def call(tool_name, **args):
        r = rpc("tools/call", {"name": tool_name, "arguments": args})["result"]
        text = r["content"][0]["text"]
        return (json.loads(text) if not r["isError"] else text), r["isError"]

    try:
        init = rpc("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                                  "clientInfo": {"name": "test", "version": "0"}})
        check(init["result"]["serverInfo"]["name"] == "xaza", "MCP initialize")
        mcp.stdin.write(json.dumps({"jsonrpc": "2.0", "method": "notifications/initialized"}) + "\n")
        tools = [t["name"] for t in rpc("tools/list")["result"]["tools"]]
        check(len(tools) == 21 and "xaza_diagnose" in tools, f"tools/list ({len(tools)} tools)")

        for _ in range(40):
            res, err = call("xaza_list_instances")
            if res["instances"] and res["instances"][0]["track"]:
                break
            time.sleep(0.25)
        check(len(res["instances"]) == 1 and res["instances"][0]["track"] == "Test Bus", "instance discovered with track name")

        params, err = call("xaza_list_parameters")
        check(not err and {p["id"] for p in params} == {"gain", "mode", "mono"}, "list parameters")
        res, err = call("xaza_set_parameters", values={"gain": -3, "mode": "Hot"})
        check(not err and res["mode"]["text"] == "Hot", "set parameters")
        res, err = call("xaza_set_parameters", values={"gain": 300})
        check(err and "outside" in res, "invalid value reported as tool error")

        res, err = call("xaza_save_preset", name="Loud/../../evil")
        check(not err and Path(res["saved"]).parent.parent == Path(home, ".xaza", "presets"), "preset name sanitised")
        call("xaza_set_parameters", values={"gain": 6})
        res, err = call("xaza_load_preset", name="Loud/../../evil")
        check(not err and abs(res["parameters"]["gain"]["value"] + 3) < 0.01, "preset restores state " + json.dumps(res)[:300])
        res, err = call("xaza_list_presets")
        check(len(sum(res.values(), [])) == 1, "list presets")

        call("xaza_set_parameters", values={"gain": 0})
        call("xaza_reset_meters")
        res, err = call("xaza_analyze", seconds=3, instance="test bus")
        if err:
            print(res)
        band = [b for b in res["spectrum"]["bands"] if b["hz"] == 1000.0][0]
        check(not err and abs(band["db"] + 6.0) < 0.2, f"analyze: 1 kHz at {band['db']} dB")
        check(res["tonal_balance"]["mid (800-2.5k Hz)"]["relative_db"] == 0.0, "analyze: tonal balance")
        check(abs(res["meters"]["lufs_short_term"] + 6.02) < 0.2, f"analyze: {res['meters']['lufs_short_term']} LUFS")

        res, err = call("xaza_run_action", action="ping", args={"x": 5})
        check(not err and res["pong"] == 5, "plugin action")
        res, err = call("xaza_get_info", instance="nothing-like-this")
        check(err and "No instance matches" in res, "unknown instance reported")
        # ---- 1.1: overview, delivery, A/B, history/undo, prompts, structured output -------------
        res, err = call("xaza_session_overview")
        inst = res["instances"][0] if not err else {}
        check(not err and inst.get("latency_samples") == 0 and inst.get("lufs_short_term") is not None, "session overview")
        res, err = call("xaza_check_delivery", platform="spotify", seconds=3)
        check(not err and res["ok"] and abs(res["platform_will_apply_db"] + 7.98) < 0.3,
              f"delivery check spotify (platform gain {res.get('platform_will_apply_db') if not err else res})")
        res, err = call("xaza_check_delivery", platform="nowhere")
        check(err and "unknown platform" in res, "unknown platform refused")

        res, err = call("xaza_try_settings", values={"gain": -6}, seconds=2)
        ok = not err and abs(res["change"]["lufs_integrated"] + 6.0) < 0.3 and not res["kept"]
        check(ok, "A/B: -6 dB measured as " + (str(res["change"].get("lufs_integrated")) if not err else res))
        params, _ = call("xaza_get_parameters", ids=["gain"])
        check(abs(params["gain"]["value"]) < 0.01, "A/B without keep restores the original")

        call("xaza_set_parameters", values={"mode": "Clean"})
        call("xaza_set_parameters", values={"gain": 4.5})
        res, err = call("xaza_history")
        check(not err and len(res["changes"]) >= 2 and "gain" in res["changes"][0]["before"], "history lists changes")
        res, err = call("xaza_undo")
        check(not err and abs(res["parameters"]["gain"]["value"]) < 0.01, "undo restores the previous value")
        res, err = call("xaza_undo")
        check(not err and res["parameters"]["mode"]["text"] == "Hot", "second undo goes one step further back")

        prompts = rpc("prompts/list")["result"]["prompts"]
        check({p["name"] for p in prompts} == {"mix_for_me", "master_for_platform", "mix_health_check", "match_reference"},
              "prompts/list")
        res, err = call("xaza_mixing_guide", topic="compression")
        check(not err and "Attack" in res["text"], "mixing guide tool")
        res_list = rpc("resources/list")["result"]["resources"]
        rd = rpc("resources/read", {"uri": "xaza://guide/eq"})["result"]["contents"][0]["text"]
        check(len(res_list) == 14 and "Frequency map" in rd, "guide as MCP resources")
        res, err = call("xaza_diagnose", seconds=2, role="track")
        check(not err and any("1000 Hz" in f["issue"] for f in res["findings"]),
              "diagnose finds the 1 kHz tone as a build-up" + ("" if not err else " " + res))
        g = rpc("prompts/get", {"name": "master_for_platform", "arguments": {"platform": "apple_music"}})
        check("apple_music" in g["result"]["messages"][0]["content"]["text"], "prompts/get fills arguments")
        g = rpc("prompts/get", {"name": "master_for_platform", "arguments": {}})
        check("error" in g, "prompts/get requires its arguments")
        r = rpc("tools/call", {"name": "xaza_get_meters", "arguments": {}})["result"]
        check("lufs_momentary" in r.get("structuredContent", {}), "structured tool output")

        r = rpc("bogus/method")
        check(r["error"]["code"] == -32601, "unknown MCP method")

        subprocess.run(server + ["--disable"], env=env, check=True, capture_output=True)
        time.sleep(1.5)
        res, err = call("xaza_get_meters")
        check(err and "OFF" in res, "disabled link reported clearly")
    finally:
        mcp.terminate()
        plugin.terminate()
        plugin.wait(10)
    print(("\nALL PASSED" if failures == 0 else "\nFAILED") + f" ({failures} failures)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
