#!/usr/bin/env bash
# XAZA Mastering Collection: macOS installer (.pkg) with VST3 / AU / Standalone choices.
# Usage: build_pkg.sh <stage dir> <version> <output dir>
#   stage: <stage>/VST3/*.vst3  <stage>/AU/*.component  <stage>/Standalone/*.app  [<stage>/Docs/*]
# Optional env: MAC_INSTALLER_IDENTITY="Developer ID Installer: Name (TEAMID)"  -> signed pkg
# Bundles must already be code-signed (see sign_and_notarize.sh) before this runs.
set -euo pipefail
STAGE=$(cd "$1" && pwd); VERSION=$2; OUT=$3
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
mkdir -p "$OUT"

component() {   # id, source folder, install location
    local id=$1 src=$2 dest=$3
    [ -d "$src" ] && [ -n "$(ls -A "$src")" ] || return 0
    mkdir -p "$WORK/root-$id"
    cp -R "$src"/. "$WORK/root-$id/"
    pkgbuild --root "$WORK/root-$id" --identifier "com.xaza.collection.$id" --version "$VERSION" \
             --install-location "$dest" "$WORK/$id.pkg"
}
component vst3       "$STAGE/VST3"       "/Library/Audio/Plug-Ins/VST3"
component au         "$STAGE/AU"         "/Library/Audio/Plug-Ins/Components"
component standalone "$STAGE/Standalone" "/Applications/XAZA"
component docs       "$STAGE/Docs"       "/Library/Application Support/XAZA/Docs"

# Distribution: one choice per component that was built
DIST="$WORK/distribution.xml"
{
  echo '<?xml version="1.0" encoding="utf-8"?>'
  echo '<installer-gui-script minSpecVersion="2">'
  echo '  <title>XAZA Mastering Collection</title>'
  echo '  <license file="EULA.txt"/>'
  echo '  <options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>'
  echo '  <domains enable_localSystem="true"/>'
  echo '  <os-version min="11.0"/>'
  echo '  <choices-outline>'
  for id in vst3 au standalone docs; do [ -f "$WORK/$id.pkg" ] && echo "    <line choice=\"$id\"/>"; done
  echo '  </choices-outline>'
  for id in vst3 au standalone docs; do
    [ -f "$WORK/$id.pkg" ] || continue
    case $id in vst3) t="VST3 plug-ins";; au) t="Audio Unit plug-ins";; standalone) t="Standalone applications";; docs) t="User guide";; esac
    echo "  <choice id=\"$id\" title=\"$t\"><pkg-ref id=\"com.xaza.collection.$id\"/></choice>"
    echo "  <pkg-ref id=\"com.xaza.collection.$id\" version=\"$VERSION\">$id.pkg</pkg-ref>"
  done
  echo '</installer-gui-script>'
} > "$DIST"

mkdir -p "$WORK/res"; cp "$HERE/../EULA.txt" "$WORK/res/EULA.txt"
PKG="$OUT/XAZA-Mastering-Collection-$VERSION-macOS.pkg"
SIGN=()
[ -n "${MAC_INSTALLER_IDENTITY:-}" ] && SIGN=(--sign "$MAC_INSTALLER_IDENTITY" --timestamp)
productbuild --distribution "$DIST" --resources "$WORK/res" --package-path "$WORK" ${SIGN[@]+"${SIGN[@]}"} "$PKG"
echo "$PKG"
