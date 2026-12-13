#!/usr/bin/env bash
# Assemble the static site into sales/site/dist (screenshots come from docs/plugins).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$HERE/dist"; mkdir -p "$HERE/dist/img"
cp "$HERE/index.html" "$HERE/dist/"
cp "$HERE/../../docs/plugins/"*.png "$HERE/dist/img/"
echo "$HERE/dist"
