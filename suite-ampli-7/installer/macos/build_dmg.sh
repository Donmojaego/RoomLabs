#!/bin/bash
set -euo pipefail

VERSION="${1:-0.1.0}"
BUILD_DIR="${2:-build-vst}"
SOLO_REL="$BUILD_DIR/Ampli7Solo_artefacts/Release"
FX3_REL="$BUILD_DIR/Ampli7RackFX3_artefacts/Release"

STAGE="$(mktemp -d)"
PKG_ROOT="$STAGE/root"
mkdir -p "$PKG_ROOT/Library/Audio/Plug-Ins/VST3" \
         "$PKG_ROOT/Library/Audio/Plug-Ins/Components" \
         "$PKG_ROOT/Applications/Room Labs Audio"

for R in "$SOLO_REL" "$FX3_REL"; do
  cp -R "$R/VST3/"*.vst3 "$PKG_ROOT/Library/Audio/Plug-Ins/VST3/"
  cp -R "$R/AU/"*.component "$PKG_ROOT/Library/Audio/Plug-Ins/Components/"
  cp -R "$R/Standalone/"*.app "$PKG_ROOT/Applications/Room Labs Audio/"
done

for B in "$PKG_ROOT/Library/Audio/Plug-Ins/VST3/"*.vst3 \
         "$PKG_ROOT/Library/Audio/Plug-Ins/Components/"*.component \
         "$PKG_ROOT/Applications/Room Labs Audio/"*.app; do
  codesign --force --deep --sign - "$B"
done

pkgbuild --root "$PKG_ROOT" \
         --identifier "com.roomlabsaudio.suiteampli7.pkg" \
         --version "$VERSION" \
         --install-location / \
         "$STAGE/SuiteAmpli7-$VERSION.pkg"

mkdir -p "$STAGE/dmg"
mv "$STAGE/SuiteAmpli7-$VERSION.pkg" "$STAGE/dmg/"

DMG_OUT="SuiteAmpli7-macOS-$VERSION.dmg"
rm -f "$DMG_OUT"
hdiutil create -volname "Suite Ampli 7 $VERSION" -srcfolder "$STAGE/dmg" -ov -format UDZO "$DMG_OUT"
rm -rf "$STAGE"
echo "DMG créé : $DMG_OUT"
