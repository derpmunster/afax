# ÄfÄX 1.0 installer prompt

> **Carried out in v1.0.0, history.** Signing was decided against (D65). How releases are made now: [RELEASING.md](../RELEASING.md).

Approved by Eetu on 2026-12-22 ("Run it"), with the recommended answers. The full text with its sources is the Claude Doc (the owner has it). Progress: `docs/ROADMAP.md`.

This prompt takes ÄfÄX from v0.8.0 to v1.0.0: one installer for Windows, one for Mac, and an installer with every release after that. It adds no new effects, so the work goes into installing, updating and removing ÄfÄX without surprises.

## Decisions for Eetu

| Decision | Recommendation | What the other answer means |
| --- | --- | --- |
| Pay Apple to sign the Mac installer? | **Yes, 99 USD a year.** Mac users can then open the installer normally. The holder's legal name becomes visible in its signature. | macOS blocks the installer until the user allows it in System Settings. Signing can be added in a later version. |
| Pay to sign the Windows installer? | **Not for 1.0.** Microsoft's own service accepts individuals only in the USA and Canada; in the EU it needs a registered business. Other certificates cost 150 to 300 USD a year, and new ones still show a warning at first. | With a registered business in the EU, Microsoft's service is the one to try. |
| What about the findings in the v0.8.0 audit (the owner has it)? | **Do what the audit recommends, before 1.0.** Old projects keep their sound, except that Output no longer works in Bypass. | They stay as they are, and 1.0 is only about the installer. |

After this was approved, Eetu called off the signing for the Mac (2026-12-23), so 1.0 has both installers unsigned. The standalone app is out too: plugins only (Eetu, 2026-12-23).

## The job

You are a release engineer who has shipped audio plugins on Windows and Mac. Make ÄfÄX 1.0.0, a free JUCE 8 multi-effect plugin with 17 effects, installable by a producer who never reads instructions. They download one file, click through it, open their DAW and find ÄfÄX there.

Eetu's standing decision (2026-12-22): **the installer is the standard for all future builds.** Build it into the normal pipeline, so that no later release needs extra work to have one.

## Rules that always hold

- **Nothing that identifies the plugin changes.** Plugin codes, bundle ID, CLAP ID, parameter IDs, file names and `fl/FlParamIds.inc` stay as they are, so old projects find the new version.
- **Never touch the user's own files.** Presets and favourites in `Documents/AfAX` survive installing, updating and removing.
- **Nothing hidden.** No bundled offers, no accounts, no tracking and no internet connection during installation.
- **Builds run on GitHub Actions only.** Certificates and passwords live in GitHub secrets, never in the repository or the logs.
- **Freeware** under the JUCE Starter licence. Plain words on every page.
- **No new features.** An idea that comes up goes under "Later" in the roadmap.

## What each installer does

| | Windows | Mac |
| --- | --- | --- |
| File | `AfAX-Windows-x64-Setup.exe` | `AfAX-macOS-Universal.pkg` |
| Made with | Inno Setup | `pkgbuild` and `productbuild` |
| VST3 | `C:\Program Files\Common Files\VST3` | `/Library/Audio/Plug-Ins/VST3` |
| CLAP | `C:\Program Files\Common Files\CLAP` | `/Library/Audio/Plug-Ins/CLAP` |
| AU | – | `/Library/Audio/Plug-Ins/Components` |
| FL Studio native | `Plugins\Fruity\Effects\AfAX` in every FL Studio found | – |
| Standalone app | `C:\Program Files\AfAX`, with a Start menu entry | `/Applications` |
| Manual, Quick Start, Preset Reference | `C:\Program Files\AfAX\Manual`, with a Start menu entry | `/Library/Application Support/AfAX/Manual` |
| Removing it | Windows *Installed apps* | An uninstall script beside the manual |

The file names carry no version number, so a website can always link to `releases/latest/download/<file>`. The pages are welcome, licence, what to install, progress and done; everything is ticked by default. Icon and pictures follow `docs/themes.md`.

- **Windows:** find every FL Studio, or let the user choose a folder. Link the C++ runtime statically and prove it. One permanent `AppId`. Remove an old `AfAX.vst3`, whether folder or file. Never leave half an installation when a DAW is open. `/VERYSILENT` works without a question.
- **Mac:** move old copies in `~/Library` to the Trash by their bundle ID. Bundles are not relocatable. The app has a microphone text and entitlement. Sign and notarize when the secrets exist, else sign the bundles ad hoc and leave the package unsigned. Refresh the AU list and pass `auval`.
- **Pipeline:** the manual is made first, and without it nothing is released. One Mac job per run. Signing switches itself on, in a protected `release` environment that pull requests never see. Every release has both installers, both zips and `SHA256SUMS.txt`; numbered ones have the demo reel and its timings too. A missing installer or a wrong version stops the release.

## Audit findings

| Effect | Change | Old projects |
| --- | --- | --- |
| Kaikuu | Resonance no longer turns the echoes down when an Echo Filter is on | Keep the old sound |
| Kaivo | None. The drop in the tail came from the demo reel's level matching, not from Kaivo (found after the prompt was written) | No change |
| MultiKompro, Räyhääjä with Clean Low | Mix below 100 % no longer thins the sound | Keep the old sound |
| MultiKompro | The Amount tooltip says when nothing is left to turn up | No change in sound |
| All | Output does nothing while Bypass is on | Changes here too |

## Tests

**On GitHub, on every run, with the finished installers:** a silent install on a clean machine; pluginval on the installed VST3 (and AU on Mac) and `afax_fl_host` on the installed FL plugin; an install over a hand-copied version and over an earlier installer, with exactly one copy left; one format only; removal that leaves only `Documents/AfAX`; signature, notarization and staple when signed; all older tests.

**By Eetu, before the release,** with the test version from the `dev` page:

1. Install on the PC where the old version already is.
2. Open an old FL Studio project that uses ÄfÄX, and check that it sounds right.
3. Add the native plugin and the VST3 to a new project.
4. Remove ÄfÄX, install it again, and check that your own presets are still there.

No one has tried the Mac installer by hand unless somebody says so. Write that in the hand-over.

## Order of work

1. This prompt and the roadmap. 2. The audit fixes. 3. The pipeline and the Windows installer. 4. The Mac installer. 5. Icon, pictures, manual and papers. 6. Version 1.0.0, the release candidate and Eetu's test. 7. The release, when Eetu says go, and a check of the published links.

**1.0 is done when** a person with no instructions can install, update and remove ÄfÄX on both systems, every test above passes, and the next version gets its installers by changing only the version number and the release notes.

**Ask Eetu only when** something costs money, changes legal text, makes an old project sound different, or can't be undone. Otherwise choose, note the reason in `DECISIONS.md` and carry on. Report honestly what was tested by a machine, what by a person, and what by nobody.
