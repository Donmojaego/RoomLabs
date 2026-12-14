#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
slug="$3"
binary="$4"
label="$5"
root="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources" "$root/delivery"
cp -R "$release/VST3/$binary.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/$binary.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/$binary.app" "$pkg/Applications/"
for file in "$pkg/Library/Audio/Plug-Ins/VST3/$binary.vst3" "$pkg/Library/Audio/Plug-Ins/Components/$binary.component" "$pkg/Applications/$binary.app"; do
  codesign --force --deep --sign - "$file"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
identifier="com.roomlabsaudio.$slug.installer"
pkgbuild --root "$pkg" --identifier "$identifier" --version "$version" --install-location / "$work/core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>$label $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="$label"><pkg-ref id="$identifier"/></choice>
  <pkg-ref id="$identifier" version="$version">core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer $label.pkg"
payload_kib=$(du -sk "$work/dmg" | awk '{print $1}')
image="$root/delivery/$slug-macOS-$version.dmg"
hdiutil create -volname "$label $version" -fs HFS+ -size "$(( (payload_kib + 1023) / 1024 + 64 ))m" \
  -srcfolder "$work/dmg" -ov -format UDZO "$image"
hdiutil verify "$image"
