#!/usr/bin/env python3
"""Builds xaza-claude-link.mcpb: a one-click Claude Desktop extension (double-click to install).
Usage: python3 build_mcpb.py [output_dir]   (default: ./dist)"""
import json
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent


def main(out_dir):
    manifest = json.loads((HERE / "mcpb" / "manifest.json").read_text())
    server = (HERE / "xaza_mcp.py").read_text()
    version = next(l for l in server.splitlines() if l.startswith("SERVER_VERSION")).split('"')[1]
    if manifest["version"] != version:
        sys.exit(f"manifest version {manifest['version']} != server version {version}")
    tools = {t["name"] for t in manifest["tools"]}
    missing = {l.split('"')[1] for l in server.splitlines() if l.strip().startswith('tool("xaza_')} - tools
    if missing:
        sys.exit(f"manifest.json lacks tools: {sorted(missing)}")
    out = Path(out_dir) / "xaza-claude-link.mcpb"
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        z.write(HERE / "mcpb" / "manifest.json", "manifest.json")
        z.write(HERE / "xaza_mcp.py", "server/xaza_mcp.py")
        z.write(HERE / "README.md", "README.md")
        for f in sorted((HERE / "knowledge").glob("*.md")):
            z.write(f, f"server/knowledge/{f.name}")
    print(out)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else HERE / "dist")
