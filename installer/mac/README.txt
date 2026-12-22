ÄfÄX for macOS 11 and newer (Apple Silicon and Intel), to copy into place by hand.

The easy way is the installer, AfAX-macOS-Universal.pkg, on the same page as this zip:
https://github.com/derpmunster/afax/releases/latest

ÄfÄX is freeware: free to use for personal and commercial work (see LICENSE.txt).

- VST3: copy AfAX.vst3 to /Library/Audio/Plug-Ins/VST3
- AU (Logic, GarageBand): copy AfAX.component to /Library/Audio/Plug-Ins/Components
- CLAP: copy AfAX.clap to /Library/Audio/Plug-Ins/CLAP
- AfAX.app runs on its own.
- Manual/ has the user manual, a 1-page Quick Start and the Preset Reference (PDF).

If you copied ÄfÄX into the Library of your own home folder before, remove it from there, or your
music program shows it twice.

If macOS blocks the plugins, this build is not signed by Apple. After copying, run this once in Terminal:
  sudo xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/AfAX.vst3 /Library/Audio/Plug-Ins/Components/AfAX.component /Library/Audio/Plug-Ins/CLAP/AfAX.clap
