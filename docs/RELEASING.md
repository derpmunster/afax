# Making a release

Every release has an installer for Windows and one for Mac. `.github/workflows/build.yml` makes and tests them.

1. Set the new version in `CMakeLists.txt` (`project(AFAX VERSION …)`) and write `docs/releases/v<version>.md`.
2. Merge to `main`. The build replaces the [dev pre-release](https://github.com/derpmunster/afax/releases/tag/dev), which has the same files a release would have. Try those.
3. Under *Actions › Build & Validate › Run workflow*, choose `main` and type the version, for example `v1.0.1`. The run stops before building if it doesn't match `CMakeLists.txt`, and publishes nothing if a test fails or an installer is missing.

A release has these files:

| File | What it is |
| --- | --- |
| `AfAX-Windows-x64-Setup.exe`, `AfAX-macOS-Universal.pkg` | The installers. The names never change, so `releases/latest/download/<file>` always gives the newest. |
| `AfAX-Windows-x64.zip`, `AfAX-macOS-Universal.zip` | The same files for copying by hand |
| `SHA256SUMS.txt` | Checksums |
| everything in `release-assets/` | The approved demo reel and its timings, on numbered releases |

*Run workflow* can also build only Windows or only macOS. That is a test and publishes nothing.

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
