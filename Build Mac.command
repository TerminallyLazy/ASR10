#!/bin/bash
# Run from Finder or Terminal with the system Bash on Apple Silicon.
set -euo pipefail
cd "$(dirname "$0")"

fail() { echo "$*" >&2; exit 1; }
[[ $(uname -s) == Darwin ]] || fail 'Copy the whole extracted folder to an Apple Silicon Mac and run this there.'
[[ $(uname -m) == arm64 ]] || fail 'Use an Apple Silicon Mac and reopen Terminal without Rosetta.'
export PATH="/opt/homebrew/bin:$PATH"
mkdir -p build-mac
log="$PWD/build-mac/build.log"
exec > >(tee "$log") 2>&1
trap 'if [[ $? != 0 ]]; then echo "Build stopped. Log: $log"; fi' EXIT

xcode-select -p >/dev/null 2>&1 && xcrun --find clang++ >/dev/null 2>&1 ||
    fail 'Run xcode-select --install in Terminal, finish installing the Apple developer tools, then try again.'
command -v brew >/dev/null || fail 'Install Apple Silicon Homebrew from https://brew.sh and run this again.'
prefix=$(brew --prefix)
[[ $prefix == /opt/homebrew ]] || fail 'Use native Apple Silicon Homebrew in /opt/homebrew, not Intel Homebrew.'

packages=(cmake pkgconf libsndfile libsamplerate rubberband)
if [[ -z ${QT_ROOT_DIR:-} ]]; then
    packages+=(qtbase qtdeclarative qtshadertools qtmultimedia)
    QT_ROOT_DIR=$prefix
fi
installed=$(brew list --formula -1)
missing=()
for package in "${packages[@]}"; do
    if ! grep -Fxq "$package" <<< "$installed"; then
        missing+=("$package")
    fi
done
if (( ${#missing[@]} )); then
    echo "Homebrew needs to install these packages and their dependencies: ${missing[*]}"
    printf 'Install now? [y/N] '
    read -r answer || answer=n
    case $answer in
        y|Y|yes|Yes|YES) brew install "${missing[@]}" ;;
        *) fail 'Installation cancelled. Run this again when ready.' ;;
    esac
fi

cmake -S . -B build-mac -G 'Unix Makefiles' -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_PREFIX_PATH="$QT_ROOT_DIR;$prefix"
cmake --build build-mac --parallel 4
ctest --test-dir build-mac --output-on-failure --no-tests=error
app="$PWD/build-mac/ASR10.app"
QT_QUICK_BACKEND=software "$app/Contents/MacOS/ASR10" --check
echo "Build and checks passed. Open $app to play."
open -R "$app" || echo 'Open the build-mac folder in Finder.'
