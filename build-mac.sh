#!/bin/bash
# Baut VST3, AU und Standalone (Apple Silicon + Intel).
#   ./build-mac.sh                  installiert VST3 und AU für den aktuellen Benutzer
#   ./build-mac.sh --pkg ZIEL.pkg   erzeugt stattdessen ein Installationspaket
# Voraussetzung: Xcode mit angenommener Lizenz und CMake (brew install cmake).
set -euo pipefail
pkg=""
if [ "${1:-}" = "--pkg" ]; then
  pkg="${2:?Zieldatei fehlt, zum Beispiel ~/Desktop/DW8000-macOS.pkg}"
  case "$pkg" in /*) ;; *) pkg="$PWD/$pkg" ;; esac
elif [ $# -gt 0 ]; then echo "Unbekannte Option: $1"; exit 1; fi
cd "$(dirname "$0")"
command -v cmake >/dev/null || { echo "CMake fehlt: brew install cmake"; exit 1; }
xcrun --find clang++ >/dev/null || { echo "Xcode fehlt: im App Store installieren, dann einmal starten"; exit 1; }

cmake -S . -B build-mac -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
      "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15
cmake --build build-mac --parallel "$(sysctl -n hw.ncpu)" --target DW8000_VST3 DW8000_AU DW8000_Standalone

out=build-mac/DW8000_artefacts/Release
if [ -n "$pkg" ]; then
  version="$(sed -n 's/^project(DW8000 VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
  bash installer/macos.sh "$version" "$out" "$pkg"
  exit
fi
vst="$HOME/Library/Audio/Plug-Ins/VST3"; au="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$vst" "$au"
ditto "$out/VST3/DW8000.vst3" "$vst/DW8000.vst3"
ditto "$out/AU/DW8000.component" "$au/DW8000.component"
for f in "$vst/DW8000.vst3" "$au/DW8000.component" "$out/Standalone/DW8000.app"; do codesign --force --deep -s - "$f"; done
echo "Fertig. Standalone: $PWD/$out/Standalone/DW8000.app"
