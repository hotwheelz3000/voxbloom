#!/bin/bash
# Builds <Product>-<version>-macOS.pkg from the compiled bundles.
# Usage: build_pkg.sh <artefacts/Release dir> <version> <out dir> [Product, default BeatBloom]
# BeatBloom uses this folder's distribution.xml and resources/; other products use a subfolder named in lower case.
set -euo pipefail
ART="$1"; VER="$2"; OUT="$3"; NAME="${4:-BeatBloom}"
LOWER="$(echo "$NAME" | tr '[:upper:]' '[:lower:]')"
HERE="$(cd "$(dirname "$0")" && pwd)"
DIR="$HERE"; [ "$NAME" != "BeatBloom" ] && DIR="$HERE/$LOWER"
WORK="$(mktemp -d)"
mkdir -p "$OUT"

stage () { # name bundle-subpath install-location
  local root="$WORK/root_$1"; mkdir -p "$root"
  ditto "$ART/$2" "$root/$(basename "$2")"
  pkgbuild --analyze --root "$root" "$WORK/$1.plist" >/dev/null
  /usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$WORK/$1.plist" || true
  pkgbuild --root "$root" --component-plist "$WORK/$1.plist" \
           --identifier "com.hotwheelzaudio.$LOWER.$1" --version "$VER" \
           --install-location "$3" "$WORK/${NAME}_$1.pkg"
}

stage au   "AU/$NAME.component"  "/Library/Audio/Plug-Ins/Components"
stage vst3 "VST3/$NAME.vst3"     "/Library/Audio/Plug-Ins/VST3"
stage app  "Standalone/$NAME.app" "/Applications"

sed "s/@VERSION@/$VER/g" "$DIR/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" \
             --resources "$DIR/resources" "$OUT/$NAME-$VER-macOS.pkg"
echo "Built $OUT/$NAME-$VER-macOS.pkg"
