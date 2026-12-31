Poljin for macOS 11 and newer (Apple Silicon and Intel), to copy into place by hand.

Poljin is freeware: free to use for personal and commercial work (see LICENSE.txt). Its home is eetusalin.fi.

The easy way is the installer, Poljin-macOS-Universal.pkg.

- The app: move Poljin.app into Applications
- VST3: copy Poljin.vst3 to /Library/Audio/Plug-Ins/VST3
- AU (Logic, GarageBand): copy Poljin.component to /Library/Audio/Plug-Ins/Components
- CLAP: copy Poljin.clap to /Library/Audio/Plug-Ins/CLAP
- Manual/ has the Quick Start, the manual and the Boards Reference (PDF).

If you copied Poljin into the Library of your own home folder before, remove it from there, or your
music program shows it twice.

If macOS blocks it: this build is not signed by Apple. After copying, run this once in Terminal:
  sudo xattr -dr com.apple.quarantine /Applications/Poljin.app /Library/Audio/Plug-Ins/VST3/Poljin.vst3 /Library/Audio/Plug-Ins/Components/Poljin.component /Library/Audio/Plug-Ins/CLAP/Poljin.clap
