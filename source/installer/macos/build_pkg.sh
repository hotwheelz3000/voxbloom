#!/bin/bash
# Builds BeatBloom-<version>-macOS.pkg from the compiled bundles.
# Usage: build_pkg.sh <artefacts/Release dir> <version> <out dir>
set -euo pipefail
ART="$1"; VER="$2"; OUT="$3"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
mkdir -p "$OUT"

stage () { # name bundle-subpath install-location id
  local root="$WORK/root_$1"; mkdir -p "$root"
  ditto "$ART/$2" "$root/$(basename "$2")"
  pkgbuild --analyze --root "$root" "$WORK/$1.plist" >/dev/null
  /usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$WORK/$1.plist" || true
  pkgbuild --root "$root" --component-plist "$WORK/$1.plist" \
           --identifier "com.hotwheelzaudio.beatbloom.$1" --version "$VER" \
           --install-location "$3" "$WORK/BeatBloom_$1.pkg"
}

stage au   "AU/BeatBloom.component"  "/Library/Audio/Plug-Ins/Components"
stage vst3 "VST3/BeatBloom.vst3"     "/Library/Audio/Plug-Ins/VST3"
stage app  "Standalone/BeatBloom.app" "/Applications"

sed "s/@VERSION@/$VER/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" \
             --resources "$HERE/resources" "$OUT/BeatBloom-$VER-macOS.pkg"
echo "Built $OUT/BeatBloom-$VER-macOS.pkg"
