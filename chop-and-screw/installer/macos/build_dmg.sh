#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources"
cp -R "$release/VST3/ChopAndScrew.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/ChopAndScrew.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/ChopAndScrew.app" "$pkg/Applications/"
for binary in "$pkg/Library/Audio/Plug-Ins/VST3/ChopAndScrew.vst3" "$pkg/Library/Audio/Plug-Ins/Components/ChopAndScrew.component" "$pkg/Applications/ChopAndScrew.app"; do
  codesign --force --deep --sign - "$binary"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
cp "$root/docs/LISEZ-MOI.txt" "$work/dmg/"
cp "$root/third-party/stretch/LICENSE.txt" "$work/dmg/Signalsmith-Stretch-MIT.txt"
cp "$root/third-party/linear/LICENSE.txt" "$work/dmg/Signalsmith-Linear-MIT.txt"
pkgbuild --root "$pkg" --identifier com.roomlabsaudio.chopandscrew.installer --version "$version" --install-location / "$work/ChopAndScrew-core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Chop &amp; Screw $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="Chop &amp; Screw"><pkg-ref id="com.roomlabsaudio.chopandscrew.installer"/></choice>
  <pkg-ref id="com.roomlabsaudio.chopandscrew.installer" version="$version">ChopAndScrew-core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer Chop and Screw.pkg"
payload_kib=$(du -sk "$work/dmg" | awk '{print $1}')
image_mib=$(( (payload_kib + 1023) / 1024 + 64 ))
image="$root/Chop-and-Screw-macOS-$version.dmg"
df -h "$work" "$root"
hdiutil create -volname "Chop & Screw $version" -fs HFS+ -size "${image_mib}m" \
  -srcfolder "$work/dmg" -ov -format UDZO "$image"
hdiutil verify "$image"
