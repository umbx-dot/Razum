#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT_DIR="$ROOT/build/wasm"
OUT_WASM="${1:-$ROOT/website/public/wasm/rzc.wasm}"
mkdir -p "$OUT_DIR/obj" "$(dirname "$OUT_WASM")"

python3 - "$ROOT/libraries" "$OUT_DIR/wasm_embedded_files.c" << 'PY'
import os, sys

lib_root = sys.argv[1]
out_path = sys.argv[2]

skip_top = {"android", "archive", "crypt", "gui", "http", "image", "internal", "net", "process", "program", "threads"}
entries = []

for dirpath, dirnames, filenames in os.walk(lib_root):
    dirnames.sort()
    filenames.sort()
    rel_dir = os.path.relpath(dirpath, lib_root)
    parts = [] if rel_dir == "." else rel_dir.split(os.sep)
    if parts and parts[0] in skip_top:
        dirnames[:] = []
        continue
    if any(p in ("linux", "windows", "winsock", "filesystem", "assembly", "native-x64", "native-riscv64") for p in parts):
        dirnames[:] = []
        continue
    for fn in filenames:
        if not fn.endswith(".rz"):
            continue
        if fn in ("os_fs.rz", "os_dir.rz", "os_dir_list.rz", "os_env.rz"):
            continue
        full = os.path.join(dirpath, fn)
        rel = os.path.relpath(full, lib_root).replace(os.sep, "/")
        data = open(full, "rb").read()
        entries.append((rel, data))

entries.sort(key=lambda x: x[0])

with open(out_path, "w", encoding="utf-8") as f:
    f.write('#include "embedded/embedded_files.h"\n\n')
    f.write('const EmbeddedFile EMBEDDED_FILES[] = {\n')
    for rel, data in entries:
        esc = (
            data.decode("utf-8")
            .replace("\\", "\\\\")
            .replace('"', '\\"')
            .replace("\r", "")
            .replace("\n", "\\n")
        )
        f.write(f'    {{"{rel}", "{esc}"}},\n')
    f.write('};\n\n')
    f.write(f'const int EMBEDDED_FILE_COUNT = {len(entries)};\n')

print(f"Generated {out_path} with {len(entries)} Wasm stdlib files")
PY

SOURCES=(
    "$OUT_DIR/wasm_embedded_files.c"
    "$ROOT/compiler/rzc/driver/load_program.c"
    "$ROOT/compiler/rzc/driver/instantiate_template.c"
    "$ROOT/compiler/rzc/driver/record_input.c"
)

for dir in common lexing syntax parsing checking analysis format linking verify codegen/wasm platform/wasm; do
    while IFS= read -r src; do
        base="$(basename "$src")"
        if [[ "$base" == "read_file.c" || "$base" == "write_file.c" ]]; then
            continue
        fi
        SOURCES+=("$src")
    done < <(find "$ROOT/compiler/rzc/$dir" -maxdepth 1 -name '*.c' | sort)
done

NEWEST_HDR="$(find "$ROOT/compiler/rzc" -name '*.h' -printf '%T@ %p\n' | sort -nr | head -n 1 | cut -d' ' -f2-)"

CFLAGS=(
    --target=wasm32
    -nostdlib
    -fno-builtin
    -O2
    -std=c17
    -Wall -Wextra -Werror
    -Wno-unused-parameter
    -DRAZUM_TOOL_VERSION=\"0.4.2\"
    -isystem "$ROOT/compiler/rzc/platform/wasm/include"
    -I "$ROOT/compiler/rzc"
)

OBJS=()
PIDS=()
JOBS="$(nproc 2>/dev/null || echo 4)"
for src in "${SOURCES[@]}"; do
    rel="${src#$ROOT/}"
    obj="$OUT_DIR/obj/${rel//\//_}.o"
    OBJS+=("$obj")
    if [[ ! -f "$obj" || "$src" -nt "$obj" || ( -n "$NEWEST_HDR" && "$NEWEST_HDR" -nt "$obj" ) ]]; then
        clang "${CFLAGS[@]}" -c "$src" -o "$obj" &
        PIDS+=($!)
        if (( ${#PIDS[@]} >= JOBS )); then
            wait "${PIDS[0]}"
            PIDS=("${PIDS[@]:1}")
        fi
    fi
done
for pid in "${PIDS[@]}"; do
    wait "$pid"
done

wasm-ld \
    --no-entry \
    --export-dynamic \
    --initial-memory=4194304 \
    --max-memory=67108864 \
    -z stack-size=2097152 \
    --gc-sections \
    --strip-all \
    -o "$OUT_WASM" \
    "${OBJS[@]}"

ls -lh "$OUT_WASM"
gzip -c -9 "$OUT_WASM" | wc -c | awk '{printf "Gzipped size: %.1f KB\n", $1/1024}'
