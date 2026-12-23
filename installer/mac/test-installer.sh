#!/bin/bash
# Installs, updates and removes the finished Mac installer on a throwaway machine and checks what is
# there after each step. Never run it on a Mac you use.
#   test-installer.sh <installer.pkg> <unpacked zip from before the installers> <version> <pluginval>
set -uo pipefail
pkg=$1 old=$2 version=$3 pluginval=$4
plugins=/Library/Audio/Plug-Ins
vst3=$plugins/VST3/AfAX.vst3 au=$plugins/Components/AfAX.component clap=$plugins/CLAP/AfAX.clap app=/Applications/AfAX.app
papers="/Library/Application Support/AfAX"
mine="$HOME/Documents/AfAX/Presets/iikuu/My preset.afaxpreset"
failed=0

check() { local what=$1; shift; if "$@" > /dev/null 2>&1; then echo "  ok    $what"; else echo "::error::$what"; failed=$((failed + 1)); fi; }
absent() { [[ ! -e "$1" ]]; }
plist() { /usr/bin/defaults read "$1/Contents/Info" "$2" 2>/dev/null; }
has_version() { [[ "$(plist "$1" CFBundleShortVersionString)" == "$version" ]]; }
no_quarantine() { ! xattr -p com.apple.quarantine "$1"; }
no_receipts() { ! pkgutil --pkgs | grep -q com.afaxaudio; }
was_moved() { [[ -n "$(sudo find "$HOME/.Trash" "$papers/Older copies" -name mine-once)" ]]; } # one of the two folders is there
install_pkg() { sudo installer -pkg "$pkg" -target / "$@"; }
remove_all() { bash "$papers/Uninstall AfAX.command" --yes; }

check_all() {
  local b
  for b in "$vst3" "$au" "$clap" "$app"; do
    check "$b, version $(plist "$b" CFBundleShortVersionString)" has_version "$b"
    check "for Apple and Intel: $b" lipo "$b/Contents/MacOS/AfAX" -verify_arch arm64 x86_64
    check "signature holds: $b" codesign --verify --strict "$b"
    check "not quarantined: $b" no_quarantine "$b"
  done
  check 'the manual' test -s "$papers/Manual/AFAX_Manual.pdf"
  check 'the Quick Start' test -s "$papers/Manual/AFAX_QuickStart.pdf"
  check 'the Preset Reference' test -s "$papers/Manual/AFAX_Preset_Reference.pdf"
  check 'the uninstaller' test -x "$papers/Uninstall AfAX.command"
}
check_nothing() {
  local b
  for b in "$vst3" "$au" "$clap" "$app" "$papers"; do check "gone: $b" absent "$b"; done
  check 'no receipts left' no_receipts
  check 'my own preset is still there' grep -q mine "$mine"
}

mkdir -p "$(dirname "$mine")"
echo mine > "$mine"

echo "== A clean machine"
check 'installs' install_pkg
check_all
check 'the app may ask for the microphone' test -n "$(plist "$app" NSMicrophoneUsageDescription)"
check 'the app has its icon' test -n "$(plist "$app" CFBundleIconFile)"
"$pluginval" --strictness-level 5 --validate-in-process --timeout-ms 300000 "$vst3" | tail -3
check 'pluginval accepts the installed VST3' test "${PIPESTATUS[0]}" -eq 0
auval -v aufx AfX1 Afax | tail -4
check 'auval accepts the installed Audio Unit, without a restart' test "${PIPESTATUS[0]}" -eq 0
if [[ -n "${INSTALLER_IDENTITY:-}" ]]; then
  check 'the package is signed' pkgutil --check-signature "$pkg"
  if [[ -n "${NOTARY_KEY:-}" ]]; then
    check 'the notarization is stapled' xcrun stapler validate "$pkg"
    check 'Gatekeeper lets it in' spctl --assess --type install "$pkg"
  fi
fi

echo "== Removing it"
remove_all
check_nothing

echo "== Over versions copied by hand, with other copies lying around"
for d in "$HOME" ""; do
  sudo mkdir -p "$d$plugins"/{VST3,Components,CLAP}
  sudo ditto "$old/AfAX.vst3" "$d$vst3"
  sudo ditto "$old/AfAX.component" "$d$au"
  sudo ditto "$old/AfAX.clap" "$d$clap"
done
sudo chown -R "$(id -u):$(id -g)" "$HOME/Library/Audio"
touch "$HOME$vst3/Contents/mine-once"
sudo touch "$vst3/Contents/left-over"
mkdir -p "$HOME/Downloads" "$HOME$plugins/VST3/Other.vst3"
ditto "$old/AfAX.app" "$HOME/Downloads/AfAX.app"
downloaded=$(plist "$HOME/Downloads/AfAX.app" CFBundleShortVersionString)
sleep 5 # time for Spotlight to notice the copy in Downloads
check 'installs' install_pkg
check_all
check 'nothing of the old VST3 is left' absent "$vst3/Contents/left-over"
for b in "$vst3" "$au" "$clap"; do check "the copy in my own Library is put away: ~$b" absent "$HOME$b"; done
check 'it was moved, not deleted' was_moved
grep -i 'older copy' /var/log/install.log | sed 's/.*preinstall: //'
check 'other plugins are left alone' test -d "$HOME$plugins/VST3/Other.vst3"
check 'the copy in Downloads is left alone' test "$(plist "$HOME/Downloads/AfAX.app" CFBundleShortVersionString)" = "$downloaded"

echo "== Once more over itself"
check 'installs' install_pkg
check_all
remove_all
check_nothing

echo "== Only one format"
choices=$(mktemp)
{
  echo '<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd"><plist version="1.0"><array>'
  for c in vst3 au app; do
    echo "<dict><key>choiceIdentifier</key><string>$c</string><key>choiceAttribute</key><string>selected</string><key>attributeSetting</key><integer>0</integer></dict>"
  done
  echo '</array></plist>'
} > "$choices"
check 'installs' install_pkg -applyChoiceChangesXML "$choices"
check 'the CLAP plugin is there' test -d "$clap"
for b in "$vst3" "$au" "$app"; do check "not there: $b" absent "$b"; done
remove_all
check_nothing

if (( failed )); then
  echo "$failed checks failed"
  tail -60 /var/log/install.log
  exit 1
fi
echo "The Mac installer passed every check."
