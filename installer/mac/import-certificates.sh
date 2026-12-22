#!/bin/bash
# On GitHub: puts the Developer ID certificates from the secrets into a keychain of their own and
# hands their names to the next steps. Does nothing without the secrets.
set -euo pipefail
if [[ -z "${CERTIFICATES:-}" ]]; then
  echo "::notice::No Apple certificates, so this Mac build is not signed."
  exit 0
fi
keychain="$RUNNER_TEMP/signing.keychain-db"
password=$(openssl rand -hex 16)
printf %s "$CERTIFICATES" | base64 --decode > "$RUNNER_TEMP/certificates.p12"
security create-keychain -p "$password" "$keychain"
security set-keychain-settings -lut 7200 "$keychain"
security unlock-keychain -p "$password" "$keychain"
security import "$RUNNER_TEMP/certificates.p12" -k "$keychain" -P "$CERTIFICATES_PASSWORD" \
  -T /usr/bin/codesign -T /usr/bin/productbuild -T /usr/bin/pkgbuild
rm "$RUNNER_TEMP/certificates.p12"
security set-key-partition-list -S apple-tool:,apple: -s -k "$password" "$keychain" > /dev/null
security list-keychains -d user -s "$keychain" login.keychain-db
name() { security find-identity -v "$keychain" | sed -n "s/.*\"\($1: .*\)\"/\1/p" | head -1; }
app=$(name "Developer ID Application") installer=$(name "Developer ID Installer")
if [[ -z "$app" || -z "$installer" ]]; then
  echo "::error::The secrets must hold a Developer ID Application and a Developer ID Installer certificate."
  exit 1
fi
{
  echo "APP_IDENTITY=$app"
  echo "INSTALLER_IDENTITY=$installer"
} >> "$GITHUB_ENV"
if [[ -n "${NOTARY_KEY_TEXT:-}" ]]; then
  printf '%s\n' "$NOTARY_KEY_TEXT" > "$RUNNER_TEMP/notary.p8"
  echo "NOTARY_KEY=$RUNNER_TEMP/notary.p8" >> "$GITHUB_ENV"
fi
