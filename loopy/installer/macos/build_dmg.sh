#!/bin/bash
# Fabrique LOOPY-macOS-<version>.dmg (installeur .pkg : AU + VST3 + application autonome)
set -euo pipefail
VERSION="$1"; REL="$2"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$(mktemp -d)"; PKGROOT="$WORK/root"
mkdir -p "$PKGROOT/Library/Audio/Plug-Ins/VST3" "$PKGROOT/Library/Audio/Plug-Ins/Components" "$PKGROOT/Applications"
cp -R "$REL/VST3/LOOPY.vst3" "$PKGROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$REL/AU/LOOPY.component" "$PKGROOT/Library/Audio/Plug-Ins/Components/"
cp -R "$REL/Standalone/LOOPY.app" "$PKGROOT/Applications/"
# la bibliothèque de boucles est téléchargée par scripts/postinstall pendant l'installation
for b in "$PKGROOT/Library/Audio/Plug-Ins/VST3/LOOPY.vst3" "$PKGROOT/Library/Audio/Plug-Ins/Components/LOOPY.component" "$PKGROOT/Applications/LOOPY.app"; do codesign --force --deep --sign - "$b"; done
mkdir -p "$WORK/dmg"
pkgbuild --root "$PKGROOT" --identifier com.roomlabsaudio.loopy --version "$VERSION" --install-location / --scripts "$ROOT/installer/macos/scripts" "$WORK/LOOPY-core.pkg"
cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>LOOPY ${VERSION} — Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <welcome file="welcome.txt"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="LOOPY"><pkg-ref id="com.roomlabsaudio.loopy"/></choice>
  <pkg-ref id="com.roomlabsaudio.loopy" version="${VERSION}">LOOPY-core.pkg</pkg-ref>
</installer-gui-script>
XML
mkdir -p "$WORK/res"; cp "$ROOT/docs/LICENCE.txt" "$WORK/res/LICENCE.txt"
printf "LOOPY %s — Room Labs Audio\n\nCet assistant installe :\n- le plugin Audio Unit et VST3\n- l'application autonome LOOPY\n- la bibliothèque LOOPY Starter (boucles, téléchargée pendant l'installation : connexion Internet nécessaire)\n" "$VERSION" > "$WORK/res/welcome.txt"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK" "$WORK/dmg/Installer LOOPY.pkg"
cp "$ROOT/docs/LISEZ-MOI.txt" "$WORK/dmg/LISEZ-MOI.txt"
OUT="$ROOT/LOOPY-macOS-${VERSION}.dmg"; rm -f "$OUT"
hdiutil create -volname "LOOPY ${VERSION}" -srcfolder "$WORK/dmg" -ov -format UDZO "$OUT"
echo "DMG : $OUT"
