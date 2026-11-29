#!/bin/bash
# Build MS-50 on macOS and install the VST3 and the AU for this user.
#   ./build.sh              pull main, build, test, install
#   ./build.sh --no-pull    build the code as it is on disk
#   ./build.sh --no-tests   skip the tests
#   ./build.sh --no-install build and test only
#   ./build.sh --universal  arm64 + x86_64 (releases only; twice the build time)
set -euo pipefail
cd "$(dirname "$0")"

pull=1; tests=1; install=1; arch="$(uname -m)"
for a in "$@"; do
    case "$a" in
        --no-pull) pull=0 ;;
        --no-tests) tests=0 ;;
        --no-install) install=0 ;;
        --universal) arch="arm64;x86_64" ;;
        *) echo "unknown option: $a" >&2; exit 2 ;;
    esac
done

command -v cmake >/dev/null || { echo "cmake not found (brew install cmake)" >&2; exit 1; }
if [ $pull = 1 ]; then git pull --ff-only; fi

cmake -B build -DCMAKE_BUILD_TYPE=Release -DMS50_BUILD_PLUGIN=ON "-DCMAKE_OSX_ARCHITECTURES=$arch"
cmake --build build --config Release --parallel
if [ $tests = 1 ]; then ctest --test-dir build -C Release --output-on-failure; fi

commit="$(git describe --always --dirty)"
if [ $install = 0 ]; then echo "Built MS-50 ($commit); not installed."; exit 0; fi

art="build/MS50_artefacts/Release"
[ -d "$art" ] || art="build/MS50_artefacts"
vst3="$HOME/Library/Audio/Plug-Ins/VST3"; au="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$vst3" "$au"
rm -rf "$vst3/MS-50.vst3" "$au/MS-50.component"
cp -R "$art/VST3/MS-50.vst3" "$vst3/"
cp -R "$art/AU/MS-50.component" "$au/"
codesign --force --deep --sign - "$vst3/MS-50.vst3" "$au/MS-50.component"
if [ -d "$art/Standalone/MS-50.app" ]; then
    mkdir -p "$HOME/Applications"; rm -rf "$HOME/Applications/MS-50.app"
    cp -R "$art/Standalone/MS-50.app" "$HOME/Applications/"
    codesign --force --deep --sign - "$HOME/Applications/MS-50.app"
fi
killall -9 AudioComponentRegistrar 2>/dev/null || true
if [ $tests = 1 ]; then auval -v aumu Ms50 Cntn | tail -5; fi
echo "Installed MS-50 ($commit): $vst3/MS-50.vst3, $au/MS-50.component"
