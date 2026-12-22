#!/bin/bash
# Signs every bundle in a folder: with the Developer ID certificate in APP_IDENTITY, or ad hoc without one.
#   sign.sh <folder>
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
for bundle in "$1"/AfAX.{vst3,component,clap,app}; do
  xattr -cr "$bundle"
  entitlements=()
  if [[ $bundle == *.app ]]; then entitlements=(--entitlements "$here/app.entitlements"); fi
  if [[ -n "${APP_IDENTITY:-}" ]]; then
    codesign --force --timestamp --options runtime ${entitlements[@]+"${entitlements[@]}"} --sign "$APP_IDENTITY" "$bundle"
  else
    codesign --force --sign - "$bundle"
  fi
  codesign --verify --strict --verbose "$bundle"
done
