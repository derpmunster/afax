#!/bin/bash
# Removes ÄfÄX. Your own presets in Documents/AfAX stay.
echo "This removes the ÄfÄX plugins, the app and the manual from this Mac."
echo "Your own presets in Documents/AfAX stay where they are."
echo
if [[ "$1" != --yes ]]; then
  read -r -p "Remove ÄfÄX? Type y and press Return: " answer
  [[ "$answer" == [yY]* ]] || { echo "Nothing was removed."; exit 0; }
  echo "macOS now asks for the password you log in with."
fi

is_afax() { [[ "$(/usr/bin/defaults read "$1/Contents/Info" CFBundleIdentifier 2>/dev/null)" == com.afaxaudio.afax ]]; }

if is_afax /Library/Audio/Plug-Ins/VST3/AfAX.vst3; then sudo /bin/rm -r /Library/Audio/Plug-Ins/VST3/AfAX.vst3; fi
if is_afax /Library/Audio/Plug-Ins/Components/AfAX.component; then sudo /bin/rm -r /Library/Audio/Plug-Ins/Components/AfAX.component; fi
if is_afax /Library/Audio/Plug-Ins/CLAP/AfAX.clap; then sudo /bin/rm -r /Library/Audio/Plug-Ins/CLAP/AfAX.clap; fi
if is_afax /Applications/AfAX.app; then sudo /bin/rm -r /Applications/AfAX.app; fi
for part in vst3 au clap app manual; do
  sudo /usr/sbin/pkgutil --forget "com.afaxaudio.afax.pkg.$part" > /dev/null 2>&1
done
if [[ -d "/Library/Application Support/AfAX" ]]; then sudo /bin/rm -r "/Library/Application Support/AfAX"; fi
/usr/bin/killall -9 AudioComponentRegistrar 2>/dev/null
echo
echo "Done. ÄfÄX is off this Mac."
