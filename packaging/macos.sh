#!/bin/bash
# Run via the CMake dmg target. Keep deployment changes out of the build app.
set -euo pipefail
source_app=$1
qt_bin=$2
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(dirname "$source_app")
stage=$(mktemp -d "$out/ASR10-stage.XXXXXX")
trap 'rm -rf "$stage"' EXIT
image="$stage/ASR-10"
app="$image/ASR10.app"
exe="$app/Contents/MacOS/ASR10"
mkdir "$image"
ditto "$source_app" "$app"
plutil -lint "$app/Contents/Info.plist"
/usr/libexec/PlistBuddy -c 'Print :NSMicrophoneUsageDescription' "$app/Contents/Info.plist" >/dev/null
archs=$(lipo -archs "$exe")
if [[ "$archs" != arm64 ]]; then
    echo "Build with -DCMAKE_OSX_ARCHITECTURES=arm64 (found $archs)" >&2
    exit 1
fi
"$qt_bin/macdeployqt" "$app" -qmldir="$root/Source/UI" -no-strip -codesign=-
# A successful deployment command alone doesn't prove a self-contained app.
# Reject any external non-system dependency, including indirect Homebrew paths.
python3 - "$app" <<'PY'
from pathlib import Path
from subprocess import check_output
import sys
app=Path(sys.argv[1])/'Contents'
exe=app/'MacOS'/'ASR10'
frameworks=app/'Frameworks'
plugins=app/'PlugIns'
for group in ('platforms','multimedia'):
    if not any((plugins/group).glob('*.dylib')):
        sys.exit(f'Missing Qt {group} plugins')
for path in app.rglob('*'):
    if path.is_symlink() or not path.is_file(): continue
    if path!=exe and path.suffix not in ('.dylib','.so') and not any(p.suffix=='.framework' and p.stem==path.name for p in path.parents): continue
    deps=check_output(['otool','-arch','arm64','-L',path],text=True).splitlines()[1:]
    for line in deps:
        dep=line.strip().split(' (compatibility version')[0]
        if dep.startswith(('/usr/lib/','/System/Library/')): continue
        if dep.startswith('@rpath/'):
            candidates=[parent/dep[7:] for parent in (frameworks,path.parent,exe.parent)]
        else:
            candidates=[Path(dep.replace('@executable_path',str(exe.parent)).replace('@loader_path',str(path.parent)))]
        if not any(p.is_file() and p.resolve().is_relative_to(app.resolve()) for p in candidates):
            sys.exit(f'Unbundled dependency: {path.name} → {dep}')
PY
codesign --verify --deep --strict "$app"
# Use the Cocoa platform plugin, without Qt SDK or development search paths.
env -i HOME="$HOME" PATH=/usr/bin:/bin TMPDIR="${TMPDIR:-/tmp}" QT_QUICK_BACKEND=software "$exe" --check
ln -s /Applications "$image/Applications"
hdiutil create -quiet -volname 'ASR-10' -srcfolder "$image" -format UDZO "$stage/ASR10-arm64.dmg"
hdiutil verify -quiet "$stage/ASR10-arm64.dmg"
mv -f "$stage/ASR10-arm64.dmg" "$out/ASR10-arm64.dmg"
(cd "$out" && shasum -a 256 ASR10-arm64.dmg >ASR10-arm64.dmg.sha256)
echo "Created $out/ASR10-arm64.dmg"
