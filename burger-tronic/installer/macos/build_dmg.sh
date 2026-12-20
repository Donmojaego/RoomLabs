#!/bin/bash
# Fabrique BurgerTronic-macOS-<version>.dmg (installeur .pkg : AU + VST3 + application autonome)
set -euo pipefail
VERSION="$1"; REL="$2"; P="BURGER TRONIC"; ID="burgertronic"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$(mktemp -d)"; PKGROOT="$WORK/root"
mkdir -p "$PKGROOT/Library/Audio/Plug-Ins/VST3" "$PKGROOT/Library/Audio/Plug-Ins/Components" "$PKGROOT/Applications"
cp -R "$REL/VST3/$P.vst3" "$PKGROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$REL/AU/$P.component" "$PKGROOT/Library/Audio/Plug-Ins/Components/"
cp -R "$REL/Standalone/$P.app" "$PKGROOT/Applications/"
for b in "$PKGROOT/Library/Audio/Plug-Ins/VST3/$P.vst3" "$PKGROOT/Library/Audio/Plug-Ins/Components/$P.component" "$PKGROOT/Applications/$P.app"; do codesign --force --deep --sign - "$b"; done
mkdir -p "$WORK/dmg"
# Bundles NON déplaçables : l'AU, le VST3 et l'application partagent le même identifiant (JUCE) ; avec le réglage par défaut
# de pkgbuild, macOS « suit » un bundle déjà installé portant cet identifiant et installe par-dessus lui au lieu du bon dossier
# (VST3 absent, AU écrasé). Chaque format va donc toujours exactement à son chemin standard.
pkgbuild --analyze --root "$PKGROOT" "$WORK/comp.plist"
n=$(/usr/libexec/PlistBuddy -c "Print" "$WORK/comp.plist" | grep -c "RootRelativeBundlePath")
for ((i = 0; i < n; i++)); do
  /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/comp.plist" 2>/dev/null || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$WORK/comp.plist"
  /usr/libexec/PlistBuddy -c "Set :$i:BundleOverwriteAction upgrade" "$WORK/comp.plist" 2>/dev/null || /usr/libexec/PlistBuddy -c "Add :$i:BundleOverwriteAction string upgrade" "$WORK/comp.plist"
done
echo "Composants du paquet (aucun déplaçable) :"; /usr/libexec/PlistBuddy -c "Print" "$WORK/comp.plist"
for ((i = 0; i < n; i++)); do
  [ "$(/usr/libexec/PlistBuddy -c "Print :$i:BundleIsRelocatable" "$WORK/comp.plist")" = "false" ] || { echo "bundle $i encore déplaçable"; exit 1; }
done
# après installation : macOS relit la liste des Audio Units (Logic, FL Studio, Ableton voient tout de suite la nouvelle version)
mkdir -p "$WORK/scripts"; printf '#!/bin/bash\nkillall -9 AudioComponentRegistrar >/dev/null 2>&1 || true\nexit 0\n' > "$WORK/scripts/postinstall"; chmod +x "$WORK/scripts/postinstall"
pkgbuild --root "$PKGROOT" --component-plist "$WORK/comp.plist" --scripts "$WORK/scripts" --identifier com.roomlabsaudio.$ID --version "$VERSION" --install-location / "$WORK/$P-core.pkg"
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
OUT="$ROOT/BurgerTronic-macOS-${VERSION}.dmg"; rm -f "$OUT"
hdiutil create -volname "$P ${VERSION}" -srcfolder "$WORK/dmg" -ov -format UDZO "$OUT"
echo "DMG : $OUT"
