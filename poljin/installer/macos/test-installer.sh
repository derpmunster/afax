#!/bin/bash
# Installs, updates and removes the finished Mac installer on a throwaway machine and checks what is there after each step.
# Never run it on a Mac you use. After ÄfÄX's installer/mac/test-installer.sh.
#   test-installer.sh <installer.pkg> <folder with the built bundles> <version> <pluginval>
set -uo pipefail
pkg=$1 files=$2 version=$3 pluginval=$4
plugins=/Library/Audio/Plug-Ins
app=/Applications/Poljin.app vst3=$plugins/VST3/Poljin.vst3 au=$plugins/Components/Poljin.component clap=$plugins/CLAP/Poljin.clap
papers="/Library/Application Support/Poljin"
mine="$HOME/Library/Application Support/Poljin/Boards/Mine.board"
decoy="$HOME/Downloads/Poljin.app" # a copy that is only lying around is nobody's business
failed=0

check() { local what=$1; shift; if "$@" > /dev/null 2>&1; then echo "  ok    $what"; else echo "::error::$what"; failed=$((failed + 1)); fi; }
absent() { [[ ! -e "$1" ]]; }
plist() { /usr/bin/defaults read "$1/Contents/Info" "$2" 2>/dev/null; }
is_poljin() { [[ "$(plist "$1" CFBundleIdentifier)" == com.afaxaudio.poljin && "$(plist "$1" CFBundleShortVersionString)" == "$version" ]]; }
no_quarantine() { ! xattr -p com.apple.quarantine "$1"; }
# Not grep -q: it stops reading at the first find, pkgutil then fails, and pipefail makes that the answer
has_receipt() { pkgutil --pkgs | grep "$1" > /dev/null; }
no_receipts() { ! has_receipt com.afaxaudio.poljin; }
was_moved() { [[ -n "$(sudo find "$HOME/.Trash" "$papers/Older copies" -name mine-once 2>/dev/null)" ]]; } # one of the two folders is there
install_pkg() { sudo installer -pkg "$pkg" -target / "$@"; }
remove_all() { bash "$papers/Uninstall Poljin.command" --yes; }

# Stand-ins for all that ÄfÄX puts on a Mac, with a receipt. Nothing here may touch them.
others=("$plugins/VST3/AfAX.vst3" "$plugins/Components/AfAX.component" "$plugins/CLAP/AfAX.clap")
make_afax() {
  local b empty
  for b in "${others[@]}"; do
    sudo mkdir -p "$b/Contents"
    echo '<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleIdentifier</key><string>com.afaxaudio.afax</string></dict></plist>' | sudo tee "$b/Contents/Info.plist" > /dev/null
  done
  sudo mkdir -p "/Library/Application Support/AfAX" "$HOME$plugins/VST3/AfAX.vst3"
  echo afax | sudo tee "/Library/Application Support/AfAX/Uninstall AfAX.command" > /dev/null
  empty=$(mktemp -d)
  mkdir -p "$empty/root"
  echo afax > "$empty/root/LICENSE.txt" # with nothing in it, a package leaves no receipt
  pkgbuild --root "$empty/root" --install-location "/Library/Application Support/AfAX" --identifier com.afaxaudio.afax.pkg.vst3 --version 1.0.0 "$empty/afax.pkg" > /dev/null
  sudo installer -pkg "$empty/afax.pkg" -target / > /dev/null
}
check_afax() {
  local b
  for b in "${others[@]}"; do check "ÄfÄX is as it was: $b" test "$(plist "$b" CFBundleIdentifier)" = com.afaxaudio.afax; done
  check 'ÄfÄX is as it was: in the home folder' test -d "$HOME$plugins/VST3/AfAX.vst3"
  check 'ÄfÄX is as it was: its papers' grep -q afax "/Library/Application Support/AfAX/Uninstall AfAX.command"
  check 'ÄfÄX is as it was: its receipt' has_receipt com.afaxaudio.afax.pkg.vst3
}

check_all() {
  local b
  for b in "$app" "$vst3" "$au" "$clap"; do
    check "$b, $(plist "$b" CFBundleIdentifier) $(plist "$b" CFBundleShortVersionString)" is_poljin "$b"
    check "for Apple and Intel: $b" lipo "$b/Contents/MacOS/Poljin" -verify_arch arm64 x86_64
    check "signature holds: $b" codesign --verify --strict "$b"
    check "not quarantined: $b" no_quarantine "$b"
  done
  check 'the app has its icon' test -s "$app/Contents/Resources/$(plist "$app" CFBundleIconFile | sed 's/\.icns$//').icns"
  check 'the app may ask for the guitar' test -n "$(plist "$app" NSMicrophoneUsageDescription)"
  for b in Quick-Start Manual Boards-Reference; do check "$b" test -s "$papers/Manual/Poljin-$b.pdf"; done
  check 'the license' test -s "$papers/LICENSE.txt"
  check 'the third-party notices' test -s "$papers/THIRD_PARTY_NOTICES.txt"
  check 'the uninstaller' test -x "$papers/Uninstall Poljin.command"
  check_afax
}
check_nothing() {
  local b
  for b in "$app" "$vst3" "$au" "$clap" "$papers"; do check "gone: $b" absent "$b"; done
  check 'no receipts left' no_receipts
  check 'my own board is still there' grep -q mine "$mine"
  check_afax
}

mkdir -p "$(dirname "$mine")"
echo mine > "$mine"
make_afax
echo "== Before anything"
check_afax

echo "== A clean machine"
sudo rm -rf "$HOME$au" # the build tested it there
check 'installs' install_pkg
check_all
"$pluginval" --strictness-level 5 --validate-in-process --timeout-ms 300000 "$vst3" | tail -3
check 'pluginval accepts the installed VST3' test "${PIPESTATUS[0]}" -eq 0
auval -v aufx PoJ1 Afax | tail -4
check 'auval accepts the installed Audio Unit, without a restart' test "${PIPESTATUS[0]}" -eq 0
"$pluginval" --strictness-level 5 --validate-in-process --timeout-ms 300000 "$au" | tail -3
check 'pluginval accepts the installed Audio Unit' test "${PIPESTATUS[0]}" -eq 0
"$app/Contents/MacOS/Poljin" & # with no audio device that anybody has allowed
running=$!
sleep 8
check 'the app starts and stays open' kill -0 "$running"
kill "$running" 2>/dev/null
wait "$running" 2>/dev/null

echo "== Removing it"
remove_all
check_nothing

echo "== Over copies made by hand, with others lying around"
for d in "$HOME" ""; do
  sudo mkdir -p "$d$plugins"/{VST3,Components,CLAP}
  sudo ditto "$files/Poljin.vst3" "$d$vst3"
  sudo ditto "$files/Poljin.component" "$d$au"
  sudo ditto "$files/Poljin.clap" "$d$clap"
done
sudo chown -R "$(id -u):$(id -g)" "$HOME/Library/Audio"
touch "$HOME$vst3/Contents/mine-once"
sudo touch "$vst3/Contents/left-over"
mkdir -p "$HOME/Downloads" "$HOME$plugins/VST3/Other.vst3"
ditto "$files/Poljin.app" "$decoy"
touch "$decoy/Contents/still-here"
sleep 5 # time for Spotlight to notice the copy in Downloads
check 'installs' install_pkg
check_all
check 'nothing of the old VST3 is left' absent "$vst3/Contents/left-over"
for b in "$vst3" "$au" "$clap"; do check "the copy in my own Library is put away: ~$b" absent "$HOME$b"; done
check 'it was moved, not deleted' was_moved
grep -i 'older copy' /var/log/install.log | sed 's/.*preinstall: //'
check 'other plugins are left alone' test -d "$HOME$plugins/VST3/Other.vst3"
check 'the copy in Downloads is left alone' test -f "$decoy/Contents/still-here"

echo "== Once more over itself"
check 'installs' install_pkg
check_all
remove_all
check_nothing

echo "== Only the app"
choices=$(mktemp)
{
  echo '<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd"><plist version="1.0"><array>'
  for c in vst3 au clap; do
    echo "<dict><key>choiceIdentifier</key><string>$c</string><key>choiceAttribute</key><string>selected</string><key>attributeSetting</key><integer>0</integer></dict>"
  done
  echo '</array></plist>'
} > "$choices"
check 'installs' install_pkg -applyChoiceChangesXML "$choices"
check 'the app is there' is_poljin "$app"
for b in "$vst3" "$au" "$clap"; do check "not there: $b" absent "$b"; done
remove_all
check_nothing

if (( failed )); then
  echo "$failed checks failed"
  tail -60 /var/log/install.log
  exit 1
fi
echo "The Mac installer passed every check."
