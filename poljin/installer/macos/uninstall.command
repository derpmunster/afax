#!/bin/bash
# Removes Poljin. Each user's own boards stay, and so does everything of ÄfÄX.
echo "This removes the Poljin app, its plugins and the manual from this Mac."
echo "Your own boards stay, in Library/Application Support/Poljin in your home folder."
echo
if [[ "${1:-}" != --yes ]]; then
  read -r -p "Remove Poljin? Type y and press Return: " answer
  [[ "$answer" == [yY]* ]] || { echo "Nothing was removed."; exit 0; }
  echo "macOS now asks for the password you log in with."
fi

is_poljin() { [[ "$(/usr/bin/defaults read "$1/Contents/Info" CFBundleIdentifier 2>/dev/null)" == com.afaxaudio.poljin ]]; }

if is_poljin /Applications/Poljin.app; then sudo /bin/rm -r /Applications/Poljin.app; fi
if is_poljin /Library/Audio/Plug-Ins/VST3/Poljin.vst3; then sudo /bin/rm -r /Library/Audio/Plug-Ins/VST3/Poljin.vst3; fi
if is_poljin /Library/Audio/Plug-Ins/Components/Poljin.component; then sudo /bin/rm -r /Library/Audio/Plug-Ins/Components/Poljin.component; fi
if is_poljin /Library/Audio/Plug-Ins/CLAP/Poljin.clap; then sudo /bin/rm -r /Library/Audio/Plug-Ins/CLAP/Poljin.clap; fi
for part in app vst3 au clap manual; do
  sudo /usr/sbin/pkgutil --forget "com.afaxaudio.poljin.pkg.$part" > /dev/null 2>&1
done
if [[ -d "/Library/Application Support/Poljin" ]]; then sudo /bin/rm -r "/Library/Application Support/Poljin"; fi
/usr/bin/killall -9 AudioComponentRegistrar 2>/dev/null
echo
echo "Done. Poljin is off this Mac."
