#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources"
cp -R "$release/VST3/TwinsDoubler.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/TwinsDoubler.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/TwinsDoubler.app" "$pkg/Applications/"
for binary in "$pkg/Library/Audio/Plug-Ins/VST3/TwinsDoubler.vst3" "$pkg/Library/Audio/Plug-Ins/Components/TwinsDoubler.component" "$pkg/Applications/TwinsDoubler.app"; do
  codesign --force --deep --sign - "$binary"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
cp "$root/docs/LISEZ-MOI.txt" "$work/dmg/"
pkgbuild --root "$pkg" --identifier com.roomlabsaudio.twinsdoubler.installer --version "$version" --install-location / "$work/TwinsDoubler-core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Twins Doubler $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="Twins Doubler"><pkg-ref id="com.roomlabsaudio.twinsdoubler.installer"/></choice>
  <pkg-ref id="com.roomlabsaudio.twinsdoubler.installer" version="$version">TwinsDoubler-core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer Twins Doubler.pkg"
payload_kib=$(du -sk "$work/dmg" | awk '{print $1}')
image_mib=$(( (payload_kib + 1023) / 1024 + 64 ))
image="$root/Twins-Doubler-macOS-$version.dmg"
df -h "$work" "$root"
hdiutil create -volname "Twins Doubler $version" -fs HFS+ -size "${image_mib}m" \
  -srcfolder "$work/dmg" -ov -format UDZO "$image"
hdiutil verify "$image"
