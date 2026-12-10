#!/bin/bash
# Fabrique A7 CHORUS FLANGER-macOS-<version>.dmg (installeur .pkg : AU + VST3 + application autonome)
set -euo pipefail
VERSION="$1"; REL="$2"; P="A7 CHORUS FLANGER"; ID="a7chorus"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$(mktemp -d)"; PKGROOT="$WORK/root"
mkdir -p "$PKGROOT/Library/Audio/Plug-Ins/VST3" "$PKGROOT/Library/Audio/Plug-Ins/Components" "$PKGROOT/Applications"
cp -R "$REL/VST3/$P.vst3" "$PKGROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$REL/AU/$P.component" "$PKGROOT/Library/Audio/Plug-Ins/Components/"
cp -R "$REL/Standalone/$P.app" "$PKGROOT/Applications/"
for b in "$PKGROOT/Library/Audio/Plug-Ins/VST3/$P.vst3" "$PKGROOT/Library/Audio/Plug-Ins/Components/$P.component" "$PKGROOT/Applications/$P.app"; do codesign --force --deep --sign - "$b"; done
mkdir -p "$WORK/dmg"
pkgbuild --root "$PKGROOT" --identifier com.roomlabsaudio.$ID --version "$VERSION" --install-location / "$WORK/$P-core.pkg"
cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>$P ${VERSION} — Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <welcome file="welcome.txt"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="$P"><pkg-ref id="com.roomlabsaudio.$ID"/></choice>
  <pkg-ref id="com.roomlabsaudio.$ID" version="${VERSION}">$P-core.pkg</pkg-ref>
</installer-gui-script>
XML
mkdir -p "$WORK/res"; cp "$ROOT/docs/LICENCE.txt" "$WORK/res/LICENCE.txt"
printf "$P %s — Room Labs Audio\n\nCet assistant installe :\n- le plugin Audio Unit et VST3\n- l'application autonome $P\n" "$VERSION" > "$WORK/res/welcome.txt"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK" "$WORK/dmg/Installer $P.pkg"
cp "$ROOT/docs/LISEZ-MOI.txt" "$WORK/dmg/LISEZ-MOI.txt"
OUT="$ROOT/A7ChorusFlanger-macOS-${VERSION}.dmg"; rm -f "$OUT"
hdiutil create -volname "$P ${VERSION}" -srcfolder "$WORK/dmg" -ov -format UDZO "$OUT"
echo "DMG : $OUT"
