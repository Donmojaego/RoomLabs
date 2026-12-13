#!/usr/bin/env bash
set -euo pipefail
version="$1"
release="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
pkg="$work/root"
mkdir -p "$pkg/Library/Audio/Plug-Ins/"{VST3,Components} "$pkg/Applications" "$work/dmg" "$work/resources"
cp -R "$release/VST3/SunsetSampler.vst3" "$pkg/Library/Audio/Plug-Ins/VST3/"
cp -R "$release/AU/SunsetSampler.component" "$pkg/Library/Audio/Plug-Ins/Components/"
cp -R "$release/Standalone/SunsetSampler.app" "$pkg/Applications/"
for binary in "$pkg/Library/Audio/Plug-Ins/VST3/SunsetSampler.vst3" "$pkg/Library/Audio/Plug-Ins/Components/SunsetSampler.component" "$pkg/Applications/SunsetSampler.app"; do
  codesign --force --deep --sign - "$binary"
done
cp "$root/docs/LICENCE.txt" "$work/resources/"
cp "$root/docs/LISEZ-MOI.txt" "$work/dmg/"
pkgbuild --root "$pkg" --identifier com.roomlabsaudio.sunsetsampler.installer --version "$version" --install-location / "$work/SunsetSampler-core.pkg"
cat > "$work/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Sunset Sampler $version · Room Labs Audio</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <license file="LICENCE.txt"/>
  <domains enable_localSystem="true"/>
  <choices-outline><line choice="core"/></choices-outline>
  <choice id="core" title="Sunset Sampler"><pkg-ref id="com.roomlabsaudio.sunsetsampler.installer"/></choice>
  <pkg-ref id="com.roomlabsaudio.sunsetsampler.installer" version="$version">SunsetSampler-core.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$work/distribution.xml" --resources "$work/resources" --package-path "$work" "$work/dmg/Installer Sunset Sampler.pkg"
payload_kib=$(du -sk "$work/dmg" | awk '{print $1}')
image_mib=$(( (payload_kib + 1023) / 1024 + 64 ))
image="$root/Sunset-Sampler-macOS-$version.dmg"
df -h "$work" "$root"
hdiutil create -volname "Sunset Sampler $version" -fs HFS+ -size "${image_mib}m" \
  -srcfolder "$work/dmg" -ov -format UDZO "$image"
hdiutil verify "$image"

