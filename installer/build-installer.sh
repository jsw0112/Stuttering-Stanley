#!/bin/bash
# Builds "Stuttering Stanley v1.0 Installer.pkg" from the built plugin bundles (macOS only).
# Usage: installer/build-installer.sh <JUCE artefacts Release dir> <output .pkg path>
set -euo pipefail

ART="$1"
OUT="$2"
VERSION="1.0.0"
NAME="Stuttering Stanley"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
mkdir -p "$WORK/pkgs"

make_component () {
    local id="$1" bundle="$2" location="$3"
    local root="$WORK/root_$id"
    mkdir -p "$root"
    cp -R "$bundle" "$root/"

    # Always install to the fixed location (don't "relocate" to an old copy elsewhere)
    pkgbuild --analyze --root "$root" "$WORK/$id.plist"
    local count
    count=$(/usr/libexec/PlistBuddy -c "Print" "$WORK/$id.plist" | grep -c "BundleIsRelocatable" || true)
    for ((i = 0; i < count; i++)); do
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/$id.plist"
    done

    pkgbuild --root "$root" \
             --component-plist "$WORK/$id.plist" \
             --identifier "com.wilko.stutteringstanley.$id" \
             --version "$VERSION" \
             --install-location "$location" \
             "$WORK/pkgs/$id.pkg"
}

make_component vst3 "$ART/VST3/$NAME.vst3"      "/Library/Audio/Plug-Ins/VST3"
make_component au   "$ART/AU/$NAME.component"   "/Library/Audio/Plug-Ins/Components"
make_component app  "$ART/Standalone/$NAME.app" "/Applications"

productbuild --distribution "$HERE/distribution.xml" \
             --resources "$HERE/resources" \
             --package-path "$WORK/pkgs" \
             "$OUT"

echo "Built: $OUT"
pkgutil --payload-files "$OUT" | head -20 || true
