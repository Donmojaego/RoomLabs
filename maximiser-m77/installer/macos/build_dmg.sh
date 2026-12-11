#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources"
cp -R "$release/VST3/MaximiserM77.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/MaximiserM77.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/MaximiserM77.app" "$pkg/Applications/"
for binary in "$pkg/Library/Audio/Plug-Ins/VST3/MaximiserM77.vst3" "$pkg/Library/Audio/Plug-Ins/Components/MaximiserM77.component" "$pkg/Applications/MaximiserM77.app"; do
  codesign --force --deep --sign - "$binary"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
cp "$root/docs/LISEZ-MOI.txt" "$work/dmg/"
pkgbuild --root "$pkg" --identifier com.roomlabsaudio.maximiserm77.installer --version "$version" --install-location / "$work/MaximiserM77-core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>MAXIMISER M77 $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="MAXIMISER M77"><pkg-ref id="com.roomlabsaudio.maximiserm77.installer"/></choice>
  <pkg-ref id="com.roomlabsaudio.maximiserm77.installer" version="$version">MaximiserM77-core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer MAXIMISER M77.pkg"
payload_kib=$(du -sk "$work/dmg" | awk '{print $1}')
image_mib=$(( (payload_kib + 1023) / 1024 + 64 ))
image="$root/Maximiser-M77-macOS-$version.dmg"
df -h "$work" "$root"
hdiutil create -volname "MAXIMISER M77 $version" -fs HFS+ -size "${image_mib}m" \
  -srcfolder "$work/dmg" -ov -format UDZO "$image"
hdiutil verify "$image"
