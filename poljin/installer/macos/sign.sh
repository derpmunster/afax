#!/bin/bash
# Signs every bundle in a folder ad hoc: without any signature, a Mac with Apple Silicon runs nothing.
#   sign.sh <folder>
set -euo pipefail
for bundle in "$1"/Poljin.{vst3,component,clap,app}; do
  xattr -cr "$bundle"
  codesign --force --sign - "$bundle"
  codesign --verify --strict --verbose "$bundle"
done
