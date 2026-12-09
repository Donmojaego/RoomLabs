#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources"
cp -R "$release/VST3/ZigZag.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/ZigZag.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/ZigZag.app" "$pkg/Applications/"
for binary in "$pkg/Library/Audio/Plug-Ins/VST3/ZigZag.vst3" "$pkg/Library/Audio/Plug-Ins/Components/ZigZag.component" "$pkg/Applications/ZigZag.app"; do
  codesign --force --deep --sign - "$binary"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
cp "$root/docs/LISEZ-MOI.txt" "$work/dmg/"
pkgbuild --root "$pkg" --identifier com.roomlabsaudio.zigzag.installer --version "$version" --install-location / "$work/ZigZag-core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>ZigZag $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="ZigZag"><pkg-ref id="com.roomlabsaudio.zigzag.installer"/></choice>
  <pkg-ref id="com.roomlabsaudio.zigzag.installer" version="$version">ZigZag-core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer ZigZag.pkg"
hdiutil create -volname "ZigZag $version" -srcfolder "$work/dmg" -ov -format UDZO "$root/ZigZag-macOS-$version.dmg"
