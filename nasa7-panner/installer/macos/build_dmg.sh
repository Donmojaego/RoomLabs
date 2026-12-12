#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources"
cp -R "$release/VST3/NASA7Panner.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/NASA7Panner.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/NASA7Panner.app" "$pkg/Applications/"
for binary in "$pkg/Library/Audio/Plug-Ins/VST3/NASA7Panner.vst3" "$pkg/Library/Audio/Plug-Ins/Components/NASA7Panner.component" "$pkg/Applications/NASA7Panner.app"; do
  codesign --force --deep --sign - "$binary"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
cp "$root/docs/LISEZ-MOI.txt" "$work/dmg/"
pkgbuild --root "$pkg" --identifier com.roomlabsaudio.nasa7panner.installer --version "$version" --install-location / "$work/NASA7Panner-core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>NASA7 Panner $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="NASA7 Panner"><pkg-ref id="com.roomlabsaudio.nasa7panner.installer"/></choice>
  <pkg-ref id="com.roomlabsaudio.nasa7panner.installer" version="$version">NASA7Panner-core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer NASA7 Panner.pkg"
payload_kib=$(du -sk "$work/dmg" | awk '{print $1}')
image_mib=$(( (payload_kib + 1023) / 1024 + 64 ))
image="$root/NASA7-Panner-macOS-$version.dmg"
df -h "$work" "$root"
hdiutil create -volname "NASA7 Panner $version" -fs HFS+ -size "${image_mib}m" \
  -srcfolder "$work/dmg" -ov -format UDZO "$image"
hdiutil verify "$image"
