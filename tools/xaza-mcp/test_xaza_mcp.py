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
    plugin = subprocess.Popen([test_binary, "--serve", "40"], env=env)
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
        check(len(tools) == 14 and "xaza_analyze" in tools, f"tools/list ({len(tools)} tools)")

        for _ in range(40):
            res, err = call("xaza_list_instances")
            if res["instances"]:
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
        band = [b for b in res["spectrum"]["bands"] if b["hz"] == 1000.0][0]
        check(not err and abs(band["db"] + 6.0) < 0.2, f"analyze: 1 kHz at {band['db']} dB")
        check(res["tonal_balance"]["mid (800-2.5k Hz)"]["relative_db"] == 0.0, "analyze: tonal balance")
        check(abs(res["meters"]["lufs_short_term"] + 6.02) < 0.2, f"analyze: {res['meters']['lufs_short_term']} LUFS")

        res, err = call("xaza_run_action", action="ping", args={"x": 5})
        check(not err and res["pong"] == 5, "plugin action")
        res, err = call("xaza_get_info", instance="nothing-like-this")
        check(err and "No instance matches" in res, "unknown instance reported")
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
