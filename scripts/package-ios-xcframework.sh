#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 2 ]; then
    echo "Usage: $0 <source.rz> <FrameworkName> [output_dir]" >&2
    exit 2
fi

SRC="$1"
NAME="$2"
OUT_DIR="${3:-.}"
RZC="${RZC:-rzc}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

"$RZC" --target ios-arm64 --shared -O "$SRC" -o "$WORK/lib${NAME}_ios.dylib"
"$RZC" --target ios-sim-arm64 --shared -O "$SRC" -o "$WORK/lib${NAME}_sim_arm64.dylib"
"$RZC" --target ios-sim-x64 --shared -O "$SRC" -o "$WORK/lib${NAME}_sim_x64.dylib"

mkdir -p "$WORK/ios/${NAME}.framework/Headers" "$WORK/sim/${NAME}.framework/Headers"
cp "$WORK/lib${NAME}_ios.dylib" "$WORK/ios/${NAME}.framework/${NAME}"
cp "$WORK/lib${NAME}_ios.h" "$WORK/ios/${NAME}.framework/Headers/${NAME}.h"
cp "$WORK/lib${NAME}_ios.h" "$WORK/sim/${NAME}.framework/Headers/${NAME}.h"

cat > "$WORK/ios/${NAME}.framework/Headers/module.modulemap" << EOF
framework module ${NAME} {
    umbrella header "${NAME}.h"
    export *
    module * { export * }
}
EOF
cp "$WORK/ios/${NAME}.framework/Headers/module.modulemap" "$WORK/sim/${NAME}.framework/Headers/module.modulemap"

for dir in "$WORK/ios/${NAME}.framework" "$WORK/sim/${NAME}.framework"; do
    cat > "$dir/Info.plist" << EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>CFBundleExecutable</key><string>${NAME}</string>
  <key>CFBundleIdentifier</key><string>dev.razum.${NAME}</string>
  <key>CFBundleName</key><string>${NAME}</string>
  <key>CFBundlePackageType</key><string>FMWK</string>
  <key>CFBundleShortVersionString</key><string>1.0</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>MinimumOSVersion</key><string>15.0</string>
</dict></plist>
EOF
done

if command -v xcodebuild >/dev/null 2>&1; then
    lipo -create "$WORK/lib${NAME}_sim_arm64.dylib" "$WORK/lib${NAME}_sim_x64.dylib" -output "$WORK/sim/${NAME}.framework/${NAME}"
    install_name_tool -id "@rpath/${NAME}.framework/${NAME}" "$WORK/ios/${NAME}.framework/${NAME}"
    install_name_tool -id "@rpath/${NAME}.framework/${NAME}" "$WORK/sim/${NAME}.framework/${NAME}"
    codesign --force --sign - "$WORK/ios/${NAME}.framework/${NAME}"
    codesign --force --sign - "$WORK/sim/${NAME}.framework/${NAME}"
    rm -rf "$OUT_DIR/${NAME}.xcframework"
    xcodebuild -create-xcframework \
        -framework "$WORK/ios/${NAME}.framework" \
        -framework "$WORK/sim/${NAME}.framework" \
        -output "$OUT_DIR/${NAME}.xcframework"
    echo "Created $OUT_DIR/${NAME}.xcframework (drag into Xcode -> Embed & Sign)"
else
    mkdir -p "$OUT_DIR/${NAME}-ios-artifacts"
    cp "$WORK/lib${NAME}_ios.dylib" "$WORK/lib${NAME}_sim_arm64.dylib" "$WORK/lib${NAME}_sim_x64.dylib" "$WORK/lib${NAME}_ios.h" "$OUT_DIR/${NAME}-ios-artifacts/"
    echo "Cross-compiled iOS dylibs + header to $OUT_DIR/${NAME}-ios-artifacts/ (run on macOS with Xcode to wrap into .xcframework)"
fi
