#!/usr/bin/env bash
# Firma (Developer ID + hardened runtime), crea un DMG, lo notariza con Apple y grapa el ticket.
# Variables necesarias (secrets de GitHub):
#   MACOS_CERT_P12        certificado "Developer ID Application" exportado como .p12, en base64
#   MACOS_CERT_PASSWORD   contraseña del .p12
#   APPLE_ID              email de la cuenta de Apple Developer
#   APPLE_APP_PASSWORD    contraseña específica de app (account.apple.com)
#   APPLE_TEAM_ID         Team ID (developer.apple.com/account -> Membership)
# Uso: scripts/macos-sign-notarize.sh <carpeta_con_bundles> <salida.dmg>
set -euo pipefail

SRC="$1"
DMG="$2"
KEYCHAIN="$RUNNER_TEMP/synthinking-signing.keychain-db"
KEYCHAIN_PASSWORD="$(uuidgen)"

# 1) Keychain temporal con el certificado
echo "$MACOS_CERT_P12" | base64 --decode > "$RUNNER_TEMP/cert.p12"
security create-keychain -p "$KEYCHAIN_PASSWORD" "$KEYCHAIN"
security set-keychain-settings -lut 21600 "$KEYCHAIN"
security unlock-keychain -p "$KEYCHAIN_PASSWORD" "$KEYCHAIN"
security import "$RUNNER_TEMP/cert.p12" -P "$MACOS_CERT_PASSWORD" -A -t cert -f pkcs12 -k "$KEYCHAIN"
security set-key-partition-list -S apple-tool:,apple: -k "$KEYCHAIN_PASSWORD" "$KEYCHAIN" > /dev/null
security list-keychains -d user -s "$KEYCHAIN" $(security list-keychains -d user | tr -d '"')
rm -f "$RUNNER_TEMP/cert.p12"

IDENTITY=$(security find-identity -v -p codesigning "$KEYCHAIN" | grep "Developer ID Application" | head -1 | sed -E 's/.*"(.*)"/\1/')
if [ -z "$IDENTITY" ]; then
  echo "No se encontró un certificado 'Developer ID Application' en el .p12" >&2
  exit 1
fi
echo "Firmando con: $IDENTITY"

# 2) Firma de cada bundle con hardened runtime
for b in "$SRC"/*.vst3 "$SRC"/*.component; do
  [ -e "$b" ] || continue
  codesign --force --deep --options runtime --timestamp --sign "$IDENTITY" "$b"
done
for b in "$SRC"/*.app; do
  [ -e "$b" ] || continue
  codesign --force --deep --options runtime --timestamp \
    --entitlements "$(dirname "$0")/Standalone.entitlements" --sign "$IDENTITY" "$b"
done
for b in "$SRC"/*; do codesign --verify --strict --verbose=2 "$b"; done

# 3) DMG firmado
cp "$(dirname "$0")/INSTALL-macOS.txt" "$SRC/LEEME - Instalar.txt"
hdiutil create -volname "Synthinking" -srcfolder "$SRC" -ov -format UDZO "$DMG"
codesign --force --timestamp --sign "$IDENTITY" "$DMG"

# 4) Notarización + grapado
xcrun notarytool submit "$DMG" --apple-id "$APPLE_ID" --password "$APPLE_APP_PASSWORD" \
  --team-id "$APPLE_TEAM_ID" --wait --timeout 30m
xcrun stapler staple "$DMG"
xcrun stapler validate "$DMG"
spctl --assess --type open --context context:primary-signature --verbose "$DMG"

security delete-keychain "$KEYCHAIN"
echo "DMG firmado y notarizado: $DMG"
