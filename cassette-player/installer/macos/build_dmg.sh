#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources"
cp -R "$release/VST3/CassettePlayer.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/CassettePlayer.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/CassettePlayer.app" "$pkg/Applications/"
for binary in "$pkg/Library/Audio/Plug-Ins/VST3/CassettePlayer.vst3" "$pkg/Library/Audio/Plug-Ins/Components/CassettePlayer.component" "$pkg/Applications/CassettePlayer.app"; do
  codesign --force --deep --sign - "$binary"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
cp "$root/docs/LISEZ-MOI.txt" "$work/dmg/"
pkgbuild --root "$pkg" --identifier com.roomlabsaudio.cassetteplayer.installer --version "$version" --install-location / "$work/CassettePlayer-core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Cassette Player $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="Cassette Player"><pkg-ref id="com.roomlabsaudio.cassetteplayer.installer"/></choice>
  <pkg-ref id="com.roomlabsaudio.cassetteplayer.installer" version="$version">CassettePlayer-core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer Cassette Player.pkg"
payload_kib=$(du -sk "$work/dmg" | awk '{print $1}')
image_mib=$(( (payload_kib + 1023) / 1024 + 64 ))
image="$root/Cassette-Player-macOS-$version.dmg"
df -h "$work" "$root"
hdiutil create -volname "Cassette Player $version" -fs HFS+ -size "${image_mib}m" \
  -srcfolder "$work/dmg" -ov -format UDZO "$image"
hdiutil verify "$image"
