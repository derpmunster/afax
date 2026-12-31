#!/bin/bash
# From ÄfÄX. The first zips of Poljin told people to copy it into their own Library. Music programs would show
# both that copy and the installed one, so each user's copy is moved to their Trash. Nothing is deleted.
#   put_away <folder in Audio/Plug-Ins> <bundle>
put_away() {
  local kind=$1 bundle=$2 now home old place
  now=$(/bin/date +%Y-%m-%d-%H%M%S)
  for home in /Users/*; do
    old="$home/Library/Audio/Plug-Ins/$kind/$bundle"
    [[ -d "$old" && ! -L "$old" ]] || continue
    if [[ "$(/usr/bin/defaults read "$old/Contents/Info" CFBundleIdentifier 2>/dev/null)" != com.afaxaudio.poljin ]]; then
      echo "Left alone, not Poljin: $old"
      continue
    fi
    place="$home/.Trash/${bundle%.*} old $now.${bundle##*.}"
    if [[ -d "$home/.Trash" && ! -L "$home/.Trash" ]] && /bin/mv -n "$old" "$place" 2>/dev/null; then
      echo "Moved an older copy to the Trash: $old"
      continue
    fi
    # macOS can keep installers out of the Trash.
    place="/Library/Application Support/Poljin/Older copies/$(/usr/bin/basename "$home") $now"
    if /bin/mkdir -p "$place" && /bin/mv -n "$old" "$place/"; then
      echo "Moved an older copy to $place: $old"
    else
      echo "Could not move an older copy: $old"
    fi
  done
  return 0
}
