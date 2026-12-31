#!/bin/bash
# Packt die gebauten Plugins in ein Installationspaket für den aktuellen Benutzer.
# Aufruf: installer/macos.sh VERSION ORDNER ZIEL.pkg   (ORDNER enthält VST3/, AU/ und Standalone/)
set -euo pipefail
[ $# -eq 3 ] || { echo "Aufruf: $0 VERSION ORDNER ZIEL.pkg"; exit 1; }
version="$1"; bin="$2"; out="$3"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
root="$tmp/root"; vst="$root/Library/Audio/Plug-Ins/VST3"; au="$root/Library/Audio/Plug-Ins/Components"; app="$root/Applications"
mkdir -p "$vst" "$au" "$app"
ditto "$bin/VST3/DW8000.vst3" "$vst/DW8000.vst3"
ditto "$bin/AU/DW8000.component" "$au/DW8000.component"
ditto "$bin/Standalone/DW8000.app" "$app/DW8000.app"
for f in "$vst/DW8000.vst3" "$au/DW8000.component" "$app/DW8000.app"; do
  codesign --force --deep -s - "$f"; codesign --verify --deep --strict "$f"
done

# Ohne diese Einstellung würde der Installer eine vorhandene Kopie an anderer Stelle überschreiben.
pkgbuild --analyze --root "$root" "$tmp/parts.plist" >/dev/null
i=0
while /usr/libexec/PlistBuddy -c "Print :$i" "$tmp/parts.plist" >/dev/null 2>&1; do
  /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsRelocatable" "$tmp/parts.plist" >/dev/null 2>&1 || true
  /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$tmp/parts.plist"
  /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsVersionChecked" "$tmp/parts.plist" >/dev/null 2>&1 || true
  /usr/libexec/PlistBuddy -c "Add :$i:BundleIsVersionChecked bool false" "$tmp/parts.plist"
  i=$((i + 1))
done
[ "$i" -eq 3 ] || { echo "Erwartet: 3 Programme im Paket, gefunden: $i"; exit 1; }

pkgbuild --root "$root" --component-plist "$tmp/parts.plist" --identifier com.sqnz-music.dw8000.pkg \
         --version "$version" --install-location / "$tmp/DW8000.pkg" >/dev/null
cat > "$tmp/dist.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>DW8000 $version</title>
  <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_anywhere="false" enable_currentUserHome="true" enable_localSystem="false"/>
  <choices-outline><line choice="all"/></choices-outline>
  <choice id="all" title="DW8000"><pkg-ref id="com.sqnz-music.dw8000.pkg"/></choice>
  <pkg-ref id="com.sqnz-music.dw8000.pkg" version="$version">DW8000.pkg</pkg-ref>
</installer-gui-script>
XML
mkdir -p "$(dirname "$out")"
productbuild --distribution "$tmp/dist.xml" --package-path "$tmp" "$out" >/dev/null
echo "Paket fertig: $out"
