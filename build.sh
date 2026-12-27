#!/bin/bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
LILU="${LILU_DIR:-$HERE/../Lilu/Lilu}"
MKSDK="${MAC_KERNEL_SDK_DIR:-$HERE/../MacKernelSDK}"
OUT="$HERE/Release"

rm -rf "$OUT/SN6140Fixup.kext"
mkdir -p "$OUT/SN6140Fixup.kext/Contents/MacOS"

FLAGS=(-arch x86_64 -mmacosx-version-min=15.0 -fapple-kext -mkernel -nostdinc
       -I"$MKSDK/Headers" -I"$LILU" -I"$LILU/Headers"
       -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -DPRODUCT_NAME=SN6140Fixup -DMODULE_VERSION=1.0.0
       -std=c++17 -fno-rtti -fno-exceptions -fno-builtin -fno-common -O2 -Wall -Wno-unused-parameter -g0)

echo "Compiling sn6140fixup.cpp..."
xcrun clang++ "${FLAGS[@]}" -c "$HERE/src/sn6140fixup.cpp" -o "$OUT/sn6140fixup.o"

echo "Compiling plugin_start.cpp..."
xcrun clang++ "${FLAGS[@]}" -c "$LILU/Library/plugin_start.cpp" -o "$OUT/plugin_start.o"

echo "Linking SN6140Fixup.kext binary..."
xcrun clang++ -arch x86_64 -mmacosx-version-min=15.0 -fapple-kext -nostdlib -Xlinker -kext \
  -L"$MKSDK/Library/universal" -lkmodc++ -lkmod \
  "$OUT/sn6140fixup.o" "$OUT/plugin_start.o" -o "$OUT/SN6140Fixup.kext/Contents/MacOS/SN6140Fixup"

cp "$HERE/src/Info.plist" "$OUT/SN6140Fixup.kext/Contents/Info.plist"
rm -f "$OUT/sn6140fixup.o" "$OUT/plugin_start.o"

(cd "$OUT" && rm -f SN6140Fixup-v1.0.0.zip && zip -rq SN6140Fixup-v1.0.0.zip SN6140Fixup.kext)
shasum -a 256 "$OUT/SN6140Fixup.kext/Contents/MacOS/SN6140Fixup"
