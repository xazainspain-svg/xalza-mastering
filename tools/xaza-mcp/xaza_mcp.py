#!/usr/bin/env python3
"""XAZA Claude Link: MCP server that lets Claude read and drive the XAZA plugins open in your DAW.

Standard library only (Python 3.9+). Talks MCP over stdio to Claude Desktop / Claude Code, and the
XAZA line protocol over 127.0.0.1 to every plugin instance that has the link switched on.

    python3 xaza_mcp.py --enable [--read-only]   switch the link on in every XAZA plugin (opt-in)
    python3 xaza_mcp.py --disable                switch it off (plugins close their socket within 1 s)
    python3 xaza_mcp.py --status                 show the open instances
    python3 xaza_mcp.py --config                 print the Claude Desktop / Claude Code configuration
    python3 xaza_mcp.py                          run as an MCP server (what Claude launches)
"""
import base64
import datetime
import json
import os
import re
import socket
import sys
import time
from pathlib import Path

SERVER_NAME = "xaza"
SERVER_VERSION = "1.0.0"
PROTOCOL_VERSIONS = ("2025-06-18", "2025-03-26", "2024-11-05")


def base_dir() -> Path:
    return Path.home() / ".xaza"


def link_dir() -> Path:
    return base_dir() / "claude-link"


def presets_dir() -> Path:
    return base_dir() / "presets"


class LinkError(Exception):
    pass


# ---- plugin side ------------------------------------------------------------------------------
def _pid_alive(pid: int) -> bool:
    if os.name == "nt" or pid <= 0:
        return True   # cannot check cheaply: keep the entry, the connect test decides
    try:
        os.kill(pid, 0)
        return True
    except ProcessLookupError:
        return False
    except PermissionError:
        return True


def _call(entry: dict, method: str, params=None, timeout: float = 10.0):
    msg = {"token": entry["token"], "id": 1, "method": method, "params": params or {}}
    with socket.create_connection(("127.0.0.1", int(entry["port"])), timeout=timeout) as s:
        s.sendall((json.dumps(msg) + "\n").encode())
        buf = b""
        while not buf.endswith(b"\n"):
            chunk = s.recv(65536)
            if not chunk:
                break
            buf += chunk
    if not buf:
        raise LinkError("the plugin closed the connection")
    reply = json.loads(buf.decode())
    if "error" in reply:
        raise LinkError(str(reply["error"]))
    return reply.get("result")


def discover() -> list:
    """Every live instance, most useful first. Stale files left by crashed hosts are removed."""
    out = []
    folder = link_dir() / "instances"
    if not folder.is_dir():
        return out
    for f in sorted(folder.glob("*.json")):
        try:
            entry = json.loads(f.read_text())
        except (OSError, ValueError):
            continue
        entry["id"] = f.stem[:8]
        try:
            with socket.create_connection(("127.0.0.1", int(entry["port"])), timeout=0.5):
                pass
        except OSError:
            if not _pid_alive(int(entry.get("pid", 0))):
                try:
                    f.unlink()
                except OSError:
                    pass
            continue
        out.append(entry)
    return out


def public(entry: dict) -> dict:
    return {k: entry.get(k) for k in ("id", "plugin", "track", "format", "host")}


def resolve(instance) -> dict:
    found = discover()
    if not found:
        state = "ON" if (link_dir() / "enabled").exists() else "OFF (run: xaza_mcp.py --enable)"
        raise LinkError(f"No XAZA plugin is reachable. Claude Link is {state}. "
                        "Open a XAZA plugin in your DAW; it connects within a second.")
    if not instance:
        if len(found) == 1:
            return found[0]
        raise LinkError("Several instances are open; pass 'instance'. Open: "
                        + json.dumps([public(e) for e in found]))
    key = str(instance).lower()
    exact = [e for e in found if e["id"] == key]
    if exact:
        return exact[0]
    hits = [e for e in found if key in str(e.get("plugin", "")).lower() or key in str(e.get("track", "")).lower()]
    if len(hits) == 1:
        return hits[0]
    if not hits:
        raise LinkError(f"No instance matches '{instance}'. Open: " + json.dumps([public(e) for e in found]))
    raise LinkError(f"'{instance}' matches several instances, use the id: " + json.dumps([public(e) for e in hits]))


# ---- presets ----------------------------------------------------------------------------------
def _safe_name(name: str) -> str:
    clean = re.sub(r"[^A-Za-z0-9 _.-]", "_", str(name)).strip(" .")
    if not clean:
        raise LinkError("invalid preset name")
    return clean[:80]


def _preset_folder(plugin: str) -> Path:
    return presets_dir() / _safe_name(plugin)


def save_preset(entry, name, overwrite=False):
    state = _call(entry, "get_state")
    params = _call(entry, "get_params")
    folder = _preset_folder(entry["plugin"])
    folder.mkdir(parents=True, exist_ok=True)
    path = folder / (_safe_name(name) + ".xazapreset")
    if path.exists() and not overwrite:
        raise LinkError(f"preset '{name}' already exists; pass overwrite=true to replace it")
    path.write_text(json.dumps({
        "plugin": entry["plugin"], "name": name,
        "saved": datetime.datetime.now().isoformat(timespec="seconds"),
        "parameters": {k: v.get("text") for k, v in params.items()},
        "state": state["state"]}, indent=1))
    return {"saved": str(path)}


def load_preset(entry, name):
    path = _preset_folder(entry["plugin"]) / (_safe_name(name) + ".xazapreset")
    if not path.exists():
        raise LinkError(f"no preset '{name}' for {entry['plugin']}; see xaza_list_presets")
    data = json.loads(path.read_text())
    base64.b64decode(data["state"], validate=True)
    _call(entry, "set_state", {"state": data["state"]})
    return {"loaded": name, "parameters": _call(entry, "get_params")}


def list_presets(plugin=None):
    out = {}
    if not presets_dir().is_dir():
        return out
    for folder in sorted(presets_dir().iterdir()):
        if folder.is_dir() and (not plugin or plugin.lower() in folder.name.lower()):
            out[folder.name] = sorted(p.stem for p in folder.glob("*.xazapreset"))
    return out


# ---- analysis helpers -------------------------------------------------------------------------
def tonal_summary(spectrum: dict) -> dict:
    """Energy per region (dB, relative to the loudest region) from the 1/3-octave bands."""
    regions = {"sub (20-60 Hz)": (20, 60), "bass (60-250 Hz)": (60, 250), "low-mid (250-800 Hz)": (250, 800),
               "mid (800-2.5k Hz)": (800, 2500), "presence (2.5-6k Hz)": (2500, 6000), "air (6-20k Hz)": (6000, 20001)}
    power, side = {}, {}
    for name, (lo, hi) in regions.items():
        p = sum(10 ** (b["db"] / 10) for b in spectrum["bands"] if lo <= b["hz"] < hi)
        s = sum(10 ** (b["side_db"] / 10) for b in spectrum["bands"] if lo <= b["hz"] < hi)
        power[name] = p
        side[name] = s
    top = max(power.values()) or 1e-30
    import math
    return {name: {"relative_db": round(10 * math.log10(max(p, 1e-30) / top), 1),
                   "side_vs_total_db": round(10 * math.log10(max(side[name], 1e-30) / max(p, 1e-30)), 1)}
            for name, p in power.items()}


def analyze(entry, seconds):
    spec = _call(entry, "get_spectrum", {"seconds": seconds}, timeout=seconds + 15)
    meters = _call(entry, "get_meters")   # read after the averaging window, so both cover the same audio
    notes = []
    tp = meters.get("true_peak_max_dbtp")
    if tp is not None and tp > -1.0:
        notes.append(f"True peak {tp:.2f} dBTP is above -1 dBTP (streaming platforms recommend <= -1).")
    if spec.get("stale"):
        notes.append("No audio is flowing through the plugin (transport stopped?): spectrum is stale.")
    if spec.get("correlation", 1) < 0:
        notes.append("Negative L/R correlation: mono compatibility problem.")
    return {"meters": meters, "tonal_balance": tonal_summary(spec), "spectrum": spec, "notes": notes,
            "meter_notes": "LUFS integrated/LRA accumulate since the last reset; reset, then play the section."}


def match_reference(entry, path, timeout=90):
    r = _call(entry, "action", {"name": "load_reference", "args": {"path": path}})
    deadline = time.time() + timeout
    while time.time() < deadline:
        r = _call(entry, "action", {"name": "reference_status"})
        if r["reference"]["valid"] and not r["reference_status"]:
            break
        if r["reference_status"].startswith("Could not"):
            raise LinkError(r["reference_status"])
        time.sleep(0.5)
    else:
        raise LinkError("reference analysis timed out")
    if not r["mix"]["valid"]:
        return {"reference": r["reference"], "mix": r["mix"],
                "next": "The mix has not been learnt yet: run action learn_mix, play the mix, then call again."}
    return _call(entry, "action", {"name": "match_reference"})


# ---- MCP tools --------------------------------------------------------------------------------
INSTANCE = {"type": "string", "description": "Instance id from xaza_list_instances, or part of the plugin or "
                                           "track name. Optional when only one instance is open."}


def tool(name, description, props=None, required=(), read_only=True):
    return {"name": name, "description": description,
            "inputSchema": {"type": "object", "properties": props or {}, "required": list(required)},
            "annotations": {"readOnlyHint": read_only, "openWorldHint": False}}


TOOLS = [
    tool("xaza_list_instances", "List the XAZA plugin instances open in the DAW (id, plugin, track, host)."),
    tool("xaza_get_info", "Plugin, host, sample rate, block size, latency and available actions of an instance.",
         {"instance": INSTANCE}),
    tool("xaza_list_parameters", "Every parameter of an instance with id, name, unit, range or choices, default, "
         "current value and display text. Call this before setting parameters.", {"instance": INSTANCE}),
    tool("xaza_get_parameters", "Current values of some or all parameters.",
         {"instance": INSTANCE, "ids": {"type": "array", "items": {"type": "string"}}}),
    tool("xaza_set_parameters", "Set parameters like a user would (the DAW records it for undo/automation). "
         "Floats take a number in the parameter's own unit (dB, Hz, ms, %), choices take the choice name or index, "
         "bools true/false. All values are validated first; if one is invalid nothing changes.",
         {"instance": INSTANCE, "values": {"type": "object", "description": "{parameter_id: value}"}},
         ["values"], read_only=False),
    tool("xaza_get_meters", "Output meters: LUFS momentary/short-term/integrated, LRA, true peak (current and max), "
         "input peak and the deepest gain reduction since the last read.", {"instance": INSTANCE}),
    tool("xaza_reset_meters", "Reset integrated loudness, LRA and max true peak (start a new measurement).",
         {"instance": INSTANCE}, read_only=False),
    tool("xaza_get_spectrum", "Output spectrum in 1/3-octave (or octave) bands from 20 Hz to 20 kHz with mid and side "
         "levels, plus peak, RMS, crest factor and L/R correlation. Levels are dB re a full-scale sine.",
         {"instance": INSTANCE,
          "seconds": {"type": "number", "description": "Averaging time 0-30 s (0 = one 0.34 s snapshot)."},
          "resolution": {"type": "string", "enum": ["third_octave", "octave"]}}),
    tool("xaza_analyze", "Mastering analysis: meters + averaged spectrum + tonal balance per region + warnings.",
         {"instance": INSTANCE, "seconds": {"type": "number", "description": "Averaging time, default 5 s."}}),
    tool("xaza_list_presets", "Presets saved through Claude, per plugin.",
         {"plugin": {"type": "string", "description": "Filter by plugin name."}}),
    tool("xaza_save_preset", "Save the complete state of an instance as a named preset.",
         {"instance": INSTANCE, "name": {"type": "string"}, "overwrite": {"type": "boolean"}}, ["name"], read_only=False),
    tool("xaza_load_preset", "Load a preset saved with xaza_save_preset into an instance of the same plugin.",
         {"instance": INSTANCE, "name": {"type": "string"}}, ["name"], read_only=False),
    tool("xaza_run_action", "Run a plugin-specific action listed by xaza_get_info (e.g. RM1 (REFERENCE): load_reference "
         "{path}, learn_mix, match_reference, reference_status).",
         {"instance": INSTANCE, "action": {"type": "string"}, "args": {"type": "object"}}, ["action"], read_only=False),
    tool("xaza_match_reference", "Reference matcher (XAZA RM1, reference matcher): analyse a "
         "reference audio file and move the learnt mix towards it (tone, loudness, dynamics, width).",
         {"instance": INSTANCE, "reference_path": {"type": "string", "description": "Absolute path of the audio file."}},
         ["reference_path"], read_only=False),
]


def run_tool(name, a):
    if name == "xaza_list_instances":
        found = discover()
        return {"enabled": (link_dir() / "enabled").exists(), "instances": [public(e) for e in found]}
    if name == "xaza_list_presets":
        return list_presets(a.get("plugin"))
    entry = resolve(a.get("instance"))
    if name == "xaza_get_info":
        return dict(_call(entry, "info"), id=entry["id"])
    if name == "xaza_list_parameters":
        return _call(entry, "list_params")
    if name == "xaza_get_parameters":
        return _call(entry, "get_params", {"ids": a["ids"]} if a.get("ids") else {})
    if name == "xaza_set_parameters":
        return _call(entry, "set_params", {"values": a.get("values", {})})
    if name == "xaza_get_meters":
        return _call(entry, "get_meters")
    if name == "xaza_reset_meters":
        return _call(entry, "reset_meters")
    if name == "xaza_get_spectrum":
        secs = float(a.get("seconds", 0) or 0)
        return _call(entry, "get_spectrum", {"seconds": secs, "resolution": a.get("resolution", "third_octave")},
                     timeout=secs + 15)
    if name == "xaza_analyze":
        return analyze(entry, float(a.get("seconds", 5) or 5))
    if name == "xaza_save_preset":
        return save_preset(entry, a["name"], bool(a.get("overwrite")))
    if name == "xaza_load_preset":
        return load_preset(entry, a["name"])
    if name == "xaza_run_action":
        return _call(entry, "action", {"name": a["action"], "args": a.get("args", {})}, timeout=30)
    if name == "xaza_match_reference":
        return match_reference(entry, a["reference_path"])
    raise LinkError(f"unknown tool {name}")


def handle(msg):
    method, mid = msg.get("method"), msg.get("id")
    if mid is None:
        return None   # notification
    if method == "initialize":
        asked = msg.get("params", {}).get("protocolVersion")
        result = {"protocolVersion": asked if asked in PROTOCOL_VERSIONS else PROTOCOL_VERSIONS[0],
                  "capabilities": {"tools": {"listChanged": False}},
                  "serverInfo": {"name": SERVER_NAME, "version": SERVER_VERSION},
                  "instructions": "Tools for the XAZA mastering plugins open in the user's DAW. Start with "
                                  "xaza_list_instances, read parameters before changing them, measure "
                                  "(xaza_analyze) before and after a change, and tell the user what you changed."}
    elif method == "ping":
        result = {}
    elif method == "tools/list":
        result = {"tools": TOOLS}
    elif method == "tools/call":
        p = msg.get("params", {})
        try:
            data = run_tool(p.get("name"), p.get("arguments") or {})
            result = {"content": [{"type": "text", "text": json.dumps(data, indent=1)}], "isError": False}
        except (LinkError, OSError, ValueError, KeyError) as e:
            result = {"content": [{"type": "text", "text": f"Error: {e}"}], "isError": True}
    else:
        return {"jsonrpc": "2.0", "id": mid, "error": {"code": -32601, "message": f"method not found: {method}"}}
    return {"jsonrpc": "2.0", "id": mid, "result": result}


def serve():
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except ValueError:
            reply = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "parse error"}}
        else:
            reply = handle(msg)
        if reply is not None:
            sys.stdout.write(json.dumps(reply) + "\n")
            sys.stdout.flush()


# ---- command line -----------------------------------------------------------------------------
def main(argv):
    if not argv:
        return serve()
    cmd = argv[0]
    if cmd == "--enable":
        link_dir().mkdir(parents=True, exist_ok=True)
        if os.name != "nt":
            os.chmod(base_dir(), 0o700)
            os.chmod(link_dir(), 0o700)
        (link_dir() / "enabled").write_text("read-only\n" if "--read-only" in argv else "read-write\n")
        print("Claude Link ON" + (" (read-only)" if "--read-only" in argv else "") + ". Open plugins connect within 1 s.")
    elif cmd == "--disable":
        try:
            (link_dir() / "enabled").unlink()
        except FileNotFoundError:
            pass
        print("Claude Link OFF. Plugins close their socket within 1 s.")
    elif cmd == "--status":
        print("enabled:", (link_dir() / "enabled").exists())
        for e in discover():
            print(" ", e["id"], e.get("plugin"), "|", e.get("track") or "-", "|", e.get("host"))
    elif cmd == "--config":
        exe = "py" if os.name == "nt" else "python3"
        cfg = {"mcpServers": {"xaza": {"command": exe, "args": [str(Path(__file__).resolve())]}}}
        print(json.dumps(cfg, indent=2))
        print(f"\nClaude Code: claude mcp add xaza -- {exe} \"{Path(__file__).resolve()}\"")
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]) or 0)
