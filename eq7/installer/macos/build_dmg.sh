#!/bin/bash
# Fabrique EQ7-macOS-<version>.dmg (installeur .pkg : AU + VST3 + application autonome)
set -euo pipefail
VERSION="$1"; REL="$2"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$(mktemp -d)"; PKGROOT="$WORK/root"
mkdir -p "$PKGROOT/Library/Audio/Plug-Ins/VST3" "$PKGROOT/Library/Audio/Plug-Ins/Components" "$PKGROOT/Applications"
cp -R "$REL/VST3/EQ7.vst3" "$PKGROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$REL/AU/EQ7.component" "$PKGROOT/Library/Audio/Plug-Ins/Components/"
cp -R "$REL/Standalone/EQ7.app" "$PKGROOT/Applications/"
for b in "$PKGROOT/Library/Audio/Plug-Ins/VST3/EQ7.vst3" "$PKGROOT/Library/Audio/Plug-Ins/Components/EQ7.component" "$PKGROOT/Applications/EQ7.app"; do codesign --force --deep --sign - "$b"; done
mkdir -p "$WORK/dmg"
pkgbuild --root "$PKGROOT" --identifier com.roomlabsaudio.eq7 --version "$VERSION" --install-location / "$WORK/EQ7-core.pkg"
cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>EQ7 ${VERSION} — Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <welcome file="welcome.txt"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="EQ7"><pkg-ref id="com.roomlabsaudio.eq7"/></choice>
  <pkg-ref id="com.roomlabsaudio.eq7" version="${VERSION}">EQ7-core.pkg</pkg-ref>
</installer-gui-script>
XML
mkdir -p "$WORK/res"; cp "$ROOT/docs/LICENCE.txt" "$WORK/res/LICENCE.txt"
printf "EQ7 %s — Room Labs Audio\n\nCet assistant installe :\n- le plugin Audio Unit et VST3\n- l'application autonome EQ7\n" "$VERSION" > "$WORK/res/welcome.txt"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK" "$WORK/dmg/Installer EQ7.pkg"
cp "$ROOT/docs/LISEZ-MOI.txt" "$WORK/dmg/LISEZ-MOI.txt"
OUT="$ROOT/EQ7-macOS-${VERSION}.dmg"; rm -f "$OUT"
hdiutil create -volname "EQ7 ${VERSION}" -srcfolder "$WORK/dmg" -ov -format UDZO "$OUT"
echo "DMG : $OUT"
