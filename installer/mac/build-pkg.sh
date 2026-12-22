#!/bin/bash
# Builds the Mac installer from the finished plugins.
#   build-pkg.sh <folder with AfAX.vst3, .component, .clap and .app> <folder with the PDFs> <version> <output.pkg>
# The plugins are signed before (sign.sh). With INSTALLER_IDENTITY set (the name of a Developer ID
# certificate in the keychain) the package is signed too, and with NOTARY_KEY, NOTARY_KEY_ID and
# NOTARY_ISSUER Apple notarizes it. Without them it stays unsigned.
set -euo pipefail
files=$1 manual=$2 version=$3 output=$4
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
work=$(mktemp -d)
mkdir -p "$work/packages" "$(dirname "$output")"

component() { # <name> <bundle> <folder it goes to>
  local name=$1 bundle=$2 target=$3 stage="$work/$1"
  mkdir -p "$stage/root" "$stage/scripts"
  ditto "$files/$bundle" "$stage/root/$bundle"
  # Relocatable bundles would be installed over any copy that Spotlight finds, in Downloads for example.
  pkgbuild --analyze --root "$stage/root" "$stage/components.plist" > /dev/null
  plutil -p "$stage/components.plist"
  plutil -replace 0.BundleIsRelocatable -bool NO "$stage/components.plist"
  plutil -replace 0.BundleIsVersionChecked -bool NO "$stage/components.plist"
  local scripts=()
  if [[ -f "$here/scripts/preinstall-$name" ]]; then
    cp "$here/scripts/preinstall-$name" "$stage/scripts/preinstall"
    cp "$here/scripts/put-away-old-copies.sh" "$stage/scripts/"
    if [[ -f "$here/scripts/postinstall-$name" ]]; then cp "$here/scripts/postinstall-$name" "$stage/scripts/postinstall"; fi
    chmod +x "$stage/scripts/"*
    scripts=(--scripts "$stage/scripts")
  fi
  pkgbuild --root "$stage/root" --component-plist "$stage/components.plist" --install-location "$target" \
    --identifier "com.afaxaudio.afax.pkg.$name" --version "$version" ${scripts[@]+"${scripts[@]}"} "$work/packages/$name.pkg"
}

component vst3 AfAX.vst3 "/Library/Audio/Plug-Ins/VST3"
component au AfAX.component "/Library/Audio/Plug-Ins/Components"
component clap AfAX.clap "/Library/Audio/Plug-Ins/CLAP"
component app AfAX.app "/Applications"

papers="$work/papers"
mkdir -p "$papers/Manual"
cp "$manual"/*.pdf "$papers/Manual/"
cp "$root/LICENSE.txt" "$papers/"
cp "$root/THIRD_PARTY_NOTICES.md" "$papers/THIRD_PARTY_NOTICES.txt"
cp "$here/uninstall.command" "$papers/Uninstall AfAX.command"
chmod 755 "$papers/Uninstall AfAX.command"
pkgbuild --root "$papers" --install-location "/Library/Application Support/AfAX" \
  --identifier com.afaxaudio.afax.pkg.manual --version "$version" "$work/packages/manual.pkg"

resources="$work/resources"
mkdir -p "$resources"
cp "$here/resources/"*.html "$root/installer/art/mac-background.png" "$resources/"
cp "$root/LICENSE.txt" "$resources/license.txt"
sed "s/@VERSION@/$version/g" "$here/distribution.xml" > "$work/distribution.xml"

signing=()
if [[ -n "${INSTALLER_IDENTITY:-}" ]]; then signing=(--sign "$INSTALLER_IDENTITY" --timestamp); fi
productbuild --distribution "$work/distribution.xml" --package-path "$work/packages" --resources "$resources" \
  ${signing[@]+"${signing[@]}"} "$output"

if [[ -n "${NOTARY_KEY:-}" && -n "${INSTALLER_IDENTITY:-}" ]]; then
  xcrun notarytool submit "$output" --key "$NOTARY_KEY" --key-id "$NOTARY_KEY_ID" --issuer "$NOTARY_ISSUER" --wait --timeout 30m
  xcrun stapler staple "$output"
fi
echo "Built $output"
