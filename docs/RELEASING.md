# Making a release

How to put out a version: read it before you change the version number or start a release run. Every release has an installer for Windows and one for Mac. `.github/workflows/build.yml` makes and tests them. **Nothing is released without the owner's yes, given for that version,** and there is no draft: step 4 publishes at once.

1. See what is in it: `git log --no-merges v<last>..main`, and the questions in [STATUS.md](STATUS.md) that block a release. Name to the owner every sound that nobody has heard.
2. Set the new version in `CMakeLists.txt` (`project(AFAX VERSION …)`) and write `docs/releases/v<version>.md`: it becomes the text of the release. Also what changes in old songs, and what nobody has tried by hand. The manual takes the number by itself; look at the counts in `README.md` and `docs/manual/afax-manual-snippet.html`.
3. Merge to `main`. The build replaces the [dev pre-release](https://github.com/derpmunster/afax/releases/tag/dev), which has the same files a release would have. Try those, then ask the owner.
4. After the yes, under *Actions › Build & Validate › Run workflow*, choose `main` and type the version, for example `v1.0.1`. The run stops before building if it doesn't match `CMakeLists.txt`, and publishes nothing if a test fails or an installer is missing. A pushed tag `v<version>` does the same.
5. Check the release page: nine files, marked as the latest. Then [STATUS.md](STATUS.md), and tell the owner what the website has to follow ([manual, website and reel](playbooks/manual-website-reel.md#website)).

While a release runs (about 33 minutes), merge nothing into `main`: a new run there cancels it.

**Published files are never replaced.** When the version is out already, running it again only puts the files of `release-assets/` on it anew. That is how a new reel comes to an old release: reel v17 to 1.4.0.

A release has these files:

| File | What it is |
| --- | --- |
| `AfAX-Windows-x64-Setup.exe`, `AfAX-macOS-Universal.pkg` | The installers. The names never change, so `releases/latest/download/<file>` always gives the newest. |
| `AfAX-Windows-x64.zip`, `AfAX-macOS-Universal.zip` | The same files for copying by hand |
| `SHA256SUMS.txt` | Checksums of the four |
| everything in `release-assets/` | The approved demo reel and its timings, on numbered releases |

*Run workflow* can also build only Windows or only macOS. That is a test and publishes nothing. **With `all` it always publishes, from whatever branch is chosen:** without a version it replaces the dev release with that branch, with one it releases it. So choose `main`.

## Where people are sent

The website, [eetusalin.fi/projects/afax](https://eetusalin.fi/projects/afax/), is the place for downloads and information (Eetu, 2026-12-29). The release notes, the manual, the README files in the zips, the installers, the demo reel and anything else people read send them there. Links that download a file straight away, such as `releases/latest/download/<file>`, are fine. A link to this repository, its releases page or its issues is not: the only one is under Source on the website's project page.

## Never change

The `AppId` in `installer/windows/AfAX.iss`, the package identifiers in `installer/mac/build-pkg.sh`, the bundle ID, the plugin codes and the file names. Updates and old projects find ÄfÄX by them.

## Signing

The installers are not signed, because nobody earns money with ÄfÄX (D65). The systems warn about them, and the manual says what to click. Should that ever change, the build signs by itself once these are in the GitHub environment **release** (*Settings › Environments*; allow only the `main` branch there). Pull requests never get them.

| Secret | What it is | Runs out |
| --- | --- | --- |
| `APPLE_CERTIFICATES_P12` | *Developer ID Application* and *Developer ID Installer* with their keys in one .p12 file, as base64 | after 5 years; needs the Apple Developer Program, 99 USD a year |
| `APPLE_CERTIFICATES_PASSWORD` | The password of that file | – |
| `APPLE_NOTARY_KEY` | The text of an App Store Connect API key (.p8) | when you revoke it |
| `APPLE_NOTARY_KEY_ID`, `APPLE_NOTARY_ISSUER` | The two IDs shown beside that key | – |
| `WINDOWS_SIGN_COMMAND` | A command that signs one file, with `$f` where its name goes | depends on the certificate |

None of them is set today (2026-12-22). When they are, update the warnings in the manual, the website snippet, both `installer/*/README.txt` files, `KNOWN_ISSUES.md` and the release notes.

## What the installer tests cover

`installer/windows/test-installer.ps1` and `installer/mac/test-installer.sh` run on GitHub's throwaway machines with the finished installers: a clean install, pluginval and `auval` on the installed plugins, the FL Studio plugin in a stand-in host, an install over hand-copied files, over an earlier installer, one format only, and removal. They change `Program Files` and `/Library`, so never run them on a computer you use.
