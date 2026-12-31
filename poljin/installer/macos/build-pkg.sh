#!/bin/bash
# Builds Poljin's Mac installer from the finished files. After ÄfÄX's installer/mac/build-pkg.sh.
#   build-pkg.sh <folder with Poljin.vst3, .component, .clap and .app> <folder with the PDFs> <version> <output.pkg>
# The bundles are signed ad hoc before (sign.sh). The package isn't signed, so macOS warns about it, and the manual says what to click.
set -euo pipefail
files=$1 manual=$2 version=$3 output=$4
here=$(cd "$(dirname "$0")" && pwd)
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
  # PERMANENT from the first release: the identifiers, by which a new version finds the old one.
  pkgbuild --root "$stage/root" --component-plist "$stage/components.plist" --install-location "$target" \
    --identifier "com.afaxaudio.poljin.pkg.$name" --version "$version" ${scripts[@]+"${scripts[@]}"} "$work/packages/$name.pkg"
}

component app Poljin.app "/Applications"
component vst3 Poljin.vst3 "/Library/Audio/Plug-Ins/VST3"
component au Poljin.component "/Library/Audio/Plug-Ins/Components"
component clap Poljin.clap "/Library/Audio/Plug-Ins/CLAP"

papers="$work/papers"
mkdir -p "$papers/Manual"
cp "$manual"/Poljin-*.pdf "$papers/Manual/"
cp "$here/../../LICENSE.txt" "$papers/"
cp "$here/../../THIRD_PARTY_NOTICES.md" "$papers/THIRD_PARTY_NOTICES.txt"
cp "$here/uninstall.command" "$papers/Uninstall Poljin.command"
chmod 755 "$papers/Uninstall Poljin.command"
pkgbuild --root "$papers" --install-location "/Library/Application Support/Poljin" \
  --identifier com.afaxaudio.poljin.pkg.manual --version "$version" "$work/packages/manual.pkg"

resources="$work/resources"
mkdir -p "$resources"
cp "$here/resources/"*.html "$here/../../tools/icon/mac-background.png" "$resources/"
cp "$here/../../LICENSE.txt" "$resources/license.txt"
sed "s/@VERSION@/$version/g" "$here/distribution.xml" > "$work/distribution.xml"
productbuild --distribution "$work/distribution.xml" --package-path "$work/packages" --resources "$resources" "$output"
echo "Built $output"
