#!/bin/bash
# Builds "Stuttering Stanley v1.0 Installer.pkg" on this Mac and opens it.
# Run in Terminal:
#   curl -fsSL https://raw.githubusercontent.com/jsw0112/Stuttering-Stanley/main/build-on-mac.sh | bash
set -euo pipefail

echo "== Stuttering Stanley: building on this Mac =="

# 1. Apple's command line tools (compiler + git). No full Xcode needed.
if ! xcode-select -p >/dev/null 2>&1 || ! command -v clang >/dev/null 2>&1; then
    echo
    echo "Apple's Command Line Tools aren't installed yet. A window will pop up:"
    echo "click Install, wait for it to finish (5-15 min), then run this same command again."
    xcode-select --install || true
    exit 0
fi

# 2. Get (or update) the source code
WORK="$HOME/Stuttering-Stanley-build"
if [ -d "$WORK/.git" ]; then
    echo "Updating source in $WORK"
    git -C "$WORK" pull --ff-only -q
else
    echo "Downloading source to $WORK"
    git clone -q https://github.com/jsw0112/Stuttering-Stanley.git "$WORK"
fi
cd "$WORK"

# 3. CMake (installed just for this user via Python if missing)
if ! command -v cmake >/dev/null 2>&1; then
    echo "Installing CMake (one time)..."
    python3 -m pip install --user --quiet --upgrade pip >/dev/null 2>&1 || true
    python3 -m pip install --user --quiet cmake
    export PATH="$(python3 -m site --user-base)/bin:$PATH"
fi
cmake --version | head -1

# 4. Build VST3 + AU + Standalone app for this Mac (downloads JUCE the first time)
CORES=$(sysctl -n hw.ncpu)
echo "Building with $CORES cores. First build takes roughly 5-15 minutes..."
cmake -B build -DCMAKE_BUILD_TYPE=Release > build-config.log 2>&1 || { tail -30 build-config.log; exit 1; }
cmake --build build --target StutterSampler_All -j"$CORES" > build.log 2>&1 || {
    echo; echo "BUILD FAILED. Last lines of the log:"; grep -E "error|Error" build.log | head -20; tail -15 build.log; exit 1; }

# 5. Sign (ad-hoc) and package
ART="build/StutterSampler_artefacts/Release"
for b in "$ART/VST3/Stuttering Stanley.vst3" "$ART/AU/Stuttering Stanley.component" "$ART/Standalone/Stuttering Stanley.app"; do
    codesign --force --deep --sign - "$b"
done

PKG="$HOME/Desktop/Stuttering Stanley v1.0 Installer.pkg"
rm -f "$PKG"
bash installer/build-installer.sh "$ART" "$PKG" > installer.log 2>&1 || { tail -20 installer.log; exit 1; }

echo
echo "Done! Installer saved to your Desktop: Stuttering Stanley v1.0 Installer.pkg"
echo "Opening it now..."
open "$PKG"
