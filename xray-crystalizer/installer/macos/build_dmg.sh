#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources"
cp -R "$release/VST3/XRayCrystalizer.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/XRayCrystalizer.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/XRayCrystalizer.app" "$pkg/Applications/"
for binary in "$pkg/Library/Audio/Plug-Ins/VST3/XRayCrystalizer.vst3" "$pkg/Library/Audio/Plug-Ins/Components/XRayCrystalizer.component" "$pkg/Applications/XRayCrystalizer.app"; do
  codesign --force --deep --sign - "$binary"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
cp "$root/docs/LISEZ-MOI.txt" "$work/dmg/"
pkgbuild --root "$pkg" --identifier com.roomlabsaudio.xraycrystalizer.installer --version "$version" --install-location / "$work/XRayCrystalizer-core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>X-Ray Crystalizer $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="X-Ray Crystalizer"><pkg-ref id="com.roomlabsaudio.xraycrystalizer.installer"/></choice>
  <pkg-ref id="com.roomlabsaudio.xraycrystalizer.installer" version="$version">XRayCrystalizer-core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer X-Ray Crystalizer.pkg"
payload_kib=$(du -sk "$work/dmg" | awk '{print $1}')
image_mib=$(( (payload_kib + 1023) / 1024 + 64 ))
image="$root/X-Ray-Crystalizer-macOS-$version.dmg"
df -h "$work" "$root"
hdiutil create -volname "X-Ray Crystalizer $version" -fs HFS+ -size "${image_mib}m" \
  -srcfolder "$work/dmg" -ov -format UDZO "$image"
hdiutil verify "$image"
