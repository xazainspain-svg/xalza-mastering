#!/usr/bin/env bash
# Code-sign every bundle in the stage (hardened runtime), or notarize + staple a finished pkg.
#   sign_and_notarize.sh sign <stage dir>        needs MAC_APP_IDENTITY="Developer ID Application: Name (TEAMID)"
#   sign_and_notarize.sh notarize <file.pkg>     needs APPLE_ID, APPLE_TEAM_ID, APPLE_APP_PASSWORD (app-specific)
set -euo pipefail
case "$1" in
  sign)
    : "${MAC_APP_IDENTITY:?MAC_APP_IDENTITY not set}"
    find "$2" -maxdepth 2 \( -name '*.vst3' -o -name '*.component' -o -name '*.app' \) -print0 |
      while IFS= read -r -d '' b; do
        codesign --force --deep --options runtime --timestamp --sign "$MAC_APP_IDENTITY" "$b"
        codesign --verify --strict --verbose=2 "$b"
      done ;;
  notarize)
    : "${APPLE_ID:?}"; : "${APPLE_TEAM_ID:?}"; : "${APPLE_APP_PASSWORD:?}"
    xcrun notarytool submit "$2" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" \
          --password "$APPLE_APP_PASSWORD" --wait --timeout 60m
    xcrun stapler staple "$2"
    spctl --assess --type install --verbose "$2" ;;
  *) echo "usage: $0 sign <stage> | notarize <pkg>"; exit 2 ;;
esac
