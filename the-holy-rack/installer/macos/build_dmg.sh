#!/bin/bash
set -euo pipefail

VERSION="${1:-0.1.0}"
ARTEFACTS="${2:-build/TheHolyRack_artefacts/Release}"
STAGE="$(mktemp -d)"
PKG_ROOT="$STAGE/root"
mkdir -p "$PKG_ROOT/Library/Audio/Plug-Ins/VST3" \
         "$PKG_ROOT/Library/Audio/Plug-Ins/Components" \
         "$PKG_ROOT/Applications/Room Labs Audio"

cp -R "$ARTEFACTS/VST3/The Holy Rack.vst3" "$PKG_ROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$ARTEFACTS/AU/The Holy Rack.component" "$PKG_ROOT/Library/Audio/Plug-Ins/Components/"
cp -R "$ARTEFACTS/Standalone/The Holy Rack.app" "$PKG_ROOT/Applications/Room Labs Audio/"

pkgbuild --root "$PKG_ROOT" \
         --identifier "com.roomlabsaudio.theholyrack.pkg" \
         --version "$VERSION" \
         "$STAGE/TheHolyRack-$VERSION.pkg"

DMG_OUT="TheHolyRack-macOS-$VERSION.dmg"
hdiutil create -volname "The Holy Rack $VERSION" -srcfolder "$STAGE/TheHolyRack-$VERSION.pkg" -ov -format UDZO "$DMG_OUT"
rm -rf "$STAGE"
echo "DMG créé : $DMG_OUT"
