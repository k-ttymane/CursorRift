#!/usr/bin/env bash
# Build and inspect a self-contained Windows Installer package on Linux or MSYS2.
set -euo pipefail
if [[ ${CR_BUILD_TRACE:-0} == 1 ]]; then set -x; fi
cd -- "$(dirname -- "$0")"
for tool in wixl msiinfo msiextract python3; do
    command -v "$tool" >/dev/null || { echo "Missing $tool (see README.md)." >&2; exit 1; }
done
version=$(cat VERSION)
if [[ ! $version =~ ^(0|[1-9][0-9]{0,2})\.(0|[1-9][0-9]{0,2})\.(0|[1-9][0-9]{0,4})$ ]]; then
    echo "Invalid VERSION" >&2; exit 1
fi
rm -f -- "build/CursorRift-${version}-x86.msi"
bash test.sh
bash build.sh
# Stable product code for one version; upgrade code and component GUIDs stay fixed.
productcode=$(python3 - "$version" <<'PY'
import sys, uuid
print(uuid.uuid5(uuid.UUID('9a597040-ac2f-4e10-bf5b-3a1c4b3559c7'), 'CursorRift/x86/' + sys.argv[1]))
PY
)
# Stage all inputs next to the WiX file (portable paths, no absolute Source paths).
stage=$(mktemp -d "$PWD/build/msi-stage.XXXXXX")
trap 'rm -rf -- "$stage"' EXIT
cp build/CursorRift.exe build/highrefresh.dll "$stage/"
cp UNLICENSE "$stage/UNLICENSE.txt"
cp assets/cursorrift.ico installer/CursorRift.wxs "$stage/"
msi="CursorRift-${version}-x86.msi"
(
    cd "$stage"
    wixl -a x86 -D "ProductVersion=$version" -D "ProductCode=$productcode" -o "$msi" CursorRift.wxs
    mkdir extracted
    msiextract -C extracted "$msi"
)
python3 installer/verify_msi.py "$stage/$msi" "$stage" "$version" "$productcode"
# Only publish the package after its metadata and exact extracted payload pass.
mv -f -- "$stage/$msi" "build/$msi"
(cd build && sha256sum highrefresh.dll CursorRift.exe "$msi" > SHA256SUMS.txt && sha256sum -c SHA256SUMS.txt)
printf '\nInstaller: %s/build/%s\n' "$PWD" "$msi"
