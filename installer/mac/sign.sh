#!/bin/bash
# Signs every bundle in a folder: with the Developer ID certificate in APP_IDENTITY, or ad hoc without one.
#   sign.sh <folder>
set -euo pipefail
for bundle in "$1"/AfAX.{vst3,component,clap}; do
  xattr -cr "$bundle"
  if [[ -n "${APP_IDENTITY:-}" ]]; then
    codesign --force --timestamp --options runtime --sign "$APP_IDENTITY" "$bundle"
  else
    codesign --force --sign - "$bundle"
  fi
  codesign --verify --strict --verbose "$bundle"
done
