# Knowledge

## Package version selection

`rz add` and `rz update` query Git tags only when selecting a stable version. An explicit tag skips that query. The lockfile records the exact tag and commit, so `rz fetch --locked` and `rz build --offline` keep working after a tag moves. Stable selection compares three unsigned 64-bit numeric components. Use an explicit tag for prereleases or packages with another version scheme. Tag selection and resolution finish before the manifest and lockfile are staged. [Package guide](docs/projects.md#install-a-source-package)

MSYS Git reads a Windows `file:///D:/...` URI as the POSIX path `/D:/...`. Windows CI puts Git for Windows on PATH before the MSYS tools so the fixture exercises the same drive-letter URLs as a native installation.

NASM 3.01 rejects `$`-escaped names in ELF `global` directives. The emitter uses plain symbol names in `global` and keeps escaping the actual labels, including names such as `eax`. [NASM ELF exports](https://www.nasm.us/doc/nasm09.html#section-9.10.5)

## Release packages

Windows builds the native setup dialog with the same C toolchain and embeds the two command-line tools and VS Code extension. The Ubuntu 22.04 packaging job targets glibc 2.35 and tests the actual packaged binaries before upload. The pinned Linux bootstrap validates the release manifest before launching the installer. [Install Razum](docs/install.md)

## Native Windows image loading

The variable-sized PE import layout puts `.text` first. Its virtual address starts at the page-aligned end of the headers, 0x1000 with the current header size. The compact layout still maps `.idata` at 0x1000 and `.text` at 0x2000. Native Windows rejected variable-import images with the old gap under error 193, while Wine loaded them. The regression checks PE header and section addresses in executables and DLLs on both build hosts. [PE section table](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#section-table-section-headers)

## Hosted test fixtures

The Wayland and X11 smoke fixture schedules a second frame while testing static windows. This lets a headless compositor stay idle between frames without requiring keyboard or pointer input. The DNS fixture binds UDP to a system-selected port first. It opens a TCP socket on the same number only for the fallback case and retries the pair if the TCP number is already in use.

The PE BSS comparison inspects the NASM-assembled listing's size and uninitialized data fields. The listing's legacy low-alignment, single-section PE with a virtual tail is rejected by native Windows. The suite runs Rasm executables and loads Rasm DLLs to verify that their page-aligned BSS is zero-filled.

Windows exposes all 32 bits of the process exit code to Python. Linux exposes the low eight bits. The numeric assembly fixture returns 264, so the two harness expectations are 264 and 8.

## Project build performance

Measured on a Ryzen 7 5700X with Windows 11 and Fedora 45 under WSL 2. The manifest example builds a report and shared library on both systems, plus a DLL client on Windows. The cold build fetches a tagged CSV package from a local Git repository into an empty cache, and the warm build reuses the outputs with `--offline`. The first four rows are medians of five runs. The mixed-language example uses one fresh build directory and one offline repeat. The native link time comes from Ninja. The Arch Linux project timings are seven-run medians, with one fresh native integration build and one warm repeat. The initial native total includes downloading and building Lua.

| Workload | Windows | WSL | Arch Linux |
|---|---:|---:|---:|
| Project cold build | 262.08 ms | 251.78 ms | 34.37 ms |
| Cold dependency resolution | 193.40 ms | 16.30 ms | 13.70 ms |
| Cold Razum targets | 59.80 ms | 229.40 ms | 14.10 ms |
| Project warm build | 10.38 ms | 5.30 ms | 6.39 ms |
| Mixed-language cold build | 3988.22 ms | 7206.36 ms | 3237.08 ms |
| Mixed-language Razum object | 23.30 ms | 6.00 ms | 6.20 ms |
| Mixed-language native link | 92.00 ms | 483.00 ms | 128.00 ms |
| Mixed-language warm build | 177.32 ms | 47.99 ms | 43.25 ms |

Ninja skipped the final link on both warm runs. The wrapper object has identical bytes across staging directories. Linux NASM reads the emitted assembly on standard input so the ELF file symbol has a stable name. Windows NASM uses `--reproducible` to remove COFF timestamp and file-name variation.

Run `python benchmarks/run_projects.py build/rz.exe --native` on Windows or `python3 benchmarks/run_projects.py build/rz --native` on Linux. Omit `--native` to measure the project driver without the Rust, Go and Lua integration. [Project guide](docs/projects.md)

### Large manifest builds

Run `python3 benchmarks/run_projects.py build/rz --compiler build/rzc --large --runs 9`. The synthetic project has 64 executable targets and 1,024 module files. Each target imports the same 16 modules and returns a constant. Timings on native Arch are medians of nine samples after one warm-up. The timer starts after source and manifest generation, and the fixture checks that the one-file edit changes the resulting program.

| Driver and compiler | Cold build | No-op rebuild | One-file rebuild |
|---|---:|---:|---:|
| Original driver, automatic encoder | 112.34 ms | 13.68 ms | 113.36 ms |
| Single-pass driver, automatic encoder | 109.10 ms | 10.71 ms | 109.89 ms |
| Single-pass driver, NASM-only compiler | 268.75 ms | 10.62 ms | 267.14 ms |

The driver now walks each input tree once, sorts the combined `.rz` and `.asm` paths and hashes their contents. Linux reuses directory entry file types when available and calls `lstat` on filesystems that omit them. The v2 stamp records an unavailable NASM explicitly and allows a supported project to build and reuse its artifacts offline. A legacy build still diagnoses NASM at the point it needs it. With the v2 stamp, an edit invalidated the whole selected target set. The benchmark uses small targets supported by the encoder, so the compiler speedup does not yet apply to large unsupported sources.

With the current built-in compiler and both NASM and the C linker set to missing paths, the same workload took 118.76 ms cold, 3.82 ms for a no-op rebuild and 11.24 ms for a one-file rebuild. The edit rebuilt one of 64 targets.

### Per-target invalidation

The same 64-target workload was measured again with the same compiler and nine runs per driver. This compares the v2 whole-project key with v3 per-target receipts.

| Workload | Whole-project key | Per-target input receipts |
|---|---:|---:|
| Cold build | 114.73 ms | 116.72 ms |
| No-op rebuild | 10.72 ms | 5.45 ms |
| One-file rebuild | 113.79 ms | 12.74 ms |
| Targets rebuilt after edit | 64 | 1 |

The compiler hashes the actual source bytes it reads and records failed file and directory probes that could later shadow an import. The driver checks each shared path once per invocation and publishes receipts with the corresponding artifacts. This first version uses exact receipts for built-in executable targets with individual file imports and no explicit target prerequisites. Legacy output, directory imports and linked target groups keep conservative invalidation. The Windows cross-build also skipped an unaffected target after an import edit under Wine with NASM unavailable. Native Windows timing is pending.

## Native project cache performance

The same Arch workload used 64 executable targets, 1,024 module files, and 16 common imports per target. Both drivers used the same compiler and NASM was installed. These are medians of nine runs per driver.

| Workload | Previous driver | Native fingerprints |
|---|---:|---:|
| Cold build | 122.00 ms | 120.26 ms |
| No-op rebuild | 6.14 ms | 3.78 ms |
| One-file rebuild | 13.21 ms | 13.40 ms |

Both drivers rebuilt one target after the edit. The driver now hashes NASM and the system linker only for conservative fallback stamps. Native receipts depend on the compiler, target settings and inputs actually read. Changing NASM invalidates legacy output while native targets stay up to date.

The December 4 Arch run used the same nine-run workload with NASM and the system linker unavailable. The medians were 115.92 ms cold, 3.78 ms with no changes and 10.91 ms after editing one target. Only that target rebuilt.

## Parallel project compilation

The Arch benchmark has 64 executable targets, 1,024 module files, and 16 common imports per target. The results are medians of nine runs after one warm-up. All rows use the same compiler, and each one-file edit rebuilt exactly one target. The release driver ran sequential compiler processes. `--jobs 1` uses bounded batches and a shared token cache in each compiler process. The default uses up to eight workers.

| Workload | 0.3.0 driver | Batched serial | Batched parallel |
|---|---:|---:|---:|
| Cold build | 117.08 ms | 47.83 ms | 17.35 ms |
| No-op rebuild | 4.00 ms | 3.84 ms | 3.77 ms |
| One-file rebuild | 11.41 ms | 10.95 ms | 10.73 ms |

Run `python3 benchmarks/run_projects.py build/rz --compiler build/rzc --large --runs 9`. Add `--jobs 1` to measure batching without concurrent workers. Each compiler worker reuses tokens only when the source bytes match. It still parses and checks each target independently and records the source files it actually read. [Project builds](docs/projects.md#parallel-builds)

## 64-target compiler regression

The Arch Linux 64-target manifest fixture uses 1,024 module files and 16 common imports per target. The figures are nine-run medians on a Ryzen 7 5700X. The fixture fails if the initial build compiles fewer than 64 targets, a no-op rebuild compiles a target, or the one-file edit rebuilds anything beyond its target. It runs the rebuilt executable to check the edit took effect. CI records elapsed times and enforces the rebuild counts.

| Workload | v0.3.1 | Development |
|---|---:|---:|
| Cold build | 17.79 ms | 17.19 ms |
| No-op rebuild | 3.84 ms | 3.87 ms |
| One-file rebuild | 11.07 ms | 10.82 ms |

## Razum project driver performance

Native Arch Linux on a Ryzen 7 5700X. The baseline is the last C driver with the Razum TOML reader. Both drivers used the same compiler binary for builds. The results are medians of seven interleaved batches of nine runs.

| Workload | Previous driver | Razum driver |
|---|---:|---:|
| 4,096-target compiler-args | 28.556 ms | 7.312 ms |
| 64-target cold build | 17.720 ms | 16.510 ms |
| 64-target no-op rebuild | 3.700 ms | 3.510 ms |
| 64-target one-file rebuild | 10.750 ms | 10.660 ms |

Target names and output names use pre-sized hash indexes. The original declaration order still controls scheduling whenever two targets are otherwise independent. Both drivers match the same per-target receipts and rebuild exactly one target after the edit. The driver also streams native artifact comparisons in 16 KiB chunks so large CMake outputs do not have to fit in memory.

Run `python3 benchmarks/run_projects.py build/rz --manifest-args 4096 --runs 9` for manifest loading and argument resolution. Run `python3 benchmarks/run_projects.py build/rz --compiler build/rzc --large --runs 9` for the build comparison.

## TOML reader performance

This measurement compares the vendored parser with the first Razum reader, which was linked as a native object during the migration. The current driver shares the reader directly. It stores exact source spans, including the opening and closing delimiters of multiline strings. Package updates use those spans to replace a tag. Floating-point and date/time literals are outside the project schema. Arrays and inline tables may nest up to 128 levels. [Project format](docs/projects.md#manifest-fields)

Native Arch Linux on a Ryzen 7 5700X. The timed loop reused the manifest input in memory and included parse allocation and cleanup. Each of the nine samples parsed 30,000, 5,000 or 650 documents for the 1-, 64- or 512-target workload. The table scales the median to 1,000 parses. The v0.3.2 parser was compiled with GCC `-O3` and the Razum reader with `rzc -O`. Both versions returned the expected target count for every run.

| Workload per 1,000 parses | v0.3.2 | Razum reader |
|---|---:|---:|
| 1 target | 2.767 ms | 1.464 ms |
| 64 targets | 67.587 ms | 38.537 ms |
| 512 targets | 544.498 ms | 307.202 ms |

The full 64-target build used the same compiled `rzc` for both drivers and took the median of seven interleaved batches of nine runs. Cold build was 26.31 to 27.29 ms, no-op was 4.03 to 3.94 ms, and one-file rebuild was 10.97 to 11.22 ms. Both drivers rebuilt exactly one target after the edit. Reproduce each batch with `python3 benchmarks/run_projects.py PATH_TO_RZ --compiler PATH_TO_RZC --large --runs 9`.

## Checked buffer performance

Native Arch Linux on a Ryzen 7 5700X. These are elapsed milliseconds measured inside each program, the median of nine runs after one warm-up. Search covers 65,000 shared slice lookups on 8 KiB buffers. Copy covers 20,000 allocations, 8 KiB copies, slice lookups and releases. File reads cover 64 reads of a cached 1 MiB file into a reusable buffer, including open, close and a checked view of each result. Tests verify the output for every sample.

| Workload | Plain | -O |
|---|---:|---:|
| Checked text, early search | 0.408 ms | 0.461 ms |
| Checked text, late search | 16.489 ms | 15.469 ms |
| Checked text, owned copy | 240.892 ms | 194.050 ms |
| Checked file buffers, 64 MiB total | 19.568 ms | 19.164 ms |

The same nine-run comparison against the pre-SSE2 compiler measured the late search at 542.746 to 16.489 ms in plain builds and 346.779 to 15.469 ms with `-O`. The early optimized search was 0.777 to 0.461 ms. SSE2 compares complete 16-byte chunks and the scalar tail reads the remaining bytes. The buffer copy and file-read timings stayed within 3%.

Existing `-O` text and filesystem probes were also compared against v0.3.1. The early text probe was 0.287 to 0.300 ms, the late probe 118.560 to 116.507 ms, and the filesystem probe 25.519 to 24.999 ms. The raw text API scans for a terminating zero. The checked API searches the supplied extent and can match embedded zero bytes.

Run `python3 benchmarks/run_libraries.py --only text --only filesystem --runs 9` and repeat with `--plain`. Add `--baseline PATH` to compare older implementations where a matching probe is available.

## Library performance

Use `benchmarks/run_libraries.py` with `--baseline PATH` to run the previous and current portable `-O` builds in alternating order. It discards a warm-up and checks each run's result. The suite covers all 18 bundled modules across Windows and Linux. The `linux` API runs on Linux. The `windows` and `winsock` API probes run on Windows. An older baseline skips modules it does not include.

The probes measure representative workloads. Most times include process startup. The archive probes write, compress, extract and compare 4 MiB of data for each format. They include both backend launches and use each host's temporary directory. The two `text` probes time the search loop in the program. The `http` probe times one local connection carrying 25,600 pipelined plain HTTP requests and includes the driver's response parsing. The two `net` probes each run 20,000 loopback request/reply pairs with 32-byte messages and check the echoed bytes. GUI tests render offscreen.

### Windows and Linux baseline

Ryzen 7 5700X, Windows 11 and Fedora under WSL 2 on November 26, 2026. Times are five-run medians in milliseconds using portable `-O`. The baseline is `eecf7eb`, before the archive library. Every measured run passed its output check. The Arch Linux column shows current portable `-O` timings with seven measured runs on the same CPU. All 86 comparable Windows programs match byte for byte in each of the plain, portable `-O` and Zen 3 builds.

| Workload | Windows before → after | WSL before → after | Arch Linux |
|---|---:|---:|---:|
| `archive.zip`, 4 MiB round trip | new → 128.973 | new → 74.502 | 99.208 |
| `archive.tar`, 4 MiB round trip | new → 53.923 | new → 18.320 | 28.413 |
| `archive.tar_gzip`, 4 MiB round trip | new → 125.181 | new → 71.245 | 98.011 |
| `archive.gzip`, 4 MiB round trip | new → 132.174 | new → 75.721 | 98.667 |
| `archive.7z`, 4 MiB round trip | new → 182.298 | new → 183.206 | 99.491 |
| `array`, 900 integer sorts | 28.182 → 28.532 | 25.696 → 25.434 | 25.281 |
| `crypt.sha256`, 23.4 MiB | 15.609 → 15.978 | 281.617 → 282.171 | 281.609 |
| `crypt.aes_gcm`, 8 MiB | 5.121 → 4.986 | 35.244 → 34.906 | 34.436 |
| `filesystem`, 32 MiB written and read back | 67.398 → 66.098 | 34.403 → 33.183 | 26.469 |
| `gui`, 400 offscreen frames | 50.799 → 50.859 | 9.540 → 9.587 | 10.294 |
| `http`, 25,600 loopback responses | 65.212 → 61.767 | 67.870 → 68.282 | 54.923 |
| `json`, 300,000 parse and lookup cycles | 90.804 → 90.699 | 90.118 → 92.243 | 87.038 |
| `linux`, 500,000 environment lookups | linux only | 37.702 → 39.067 | 78.146 |
| `math`, 1.5 million square root, sine and log groups | 84.077 → 86.151 | 81.975 → 83.165 | 81.319 |
| `net.tcp`, 20,000 loopback round trips | 193.210 → 191.493 | 183.264 → 183.582 | 148.096 |
| `net.udp`, 20,000 loopback round trips | 183.151 → 182.669 | 138.659 → 138.587 | 132.941 |
| `process`, 25 child launches with captured output | 251.299 → 250.687 | 78.546 → 78.574 | 130.678 |
| `program`, 25,000 small allocations and frees | 4.393 → 4.127 | 3.335 → 3.359 | 3.443 |
| `stdio`, 120,000 numbered lines written to a pipe | 12.352 → 12.773 | 9.830 → 9.918 | 10.353 |
| `text.early`, 65,000 searches with the match at byte 7 | 0.197 → 0.201 | 0.204 → 0.229 | 0.243 |
| `text.late`, 65,000 searches with the match at byte 8,191 | 120.273 → 122.720 | 119.391 → 120.080 | 122.494 |
| `threads`, 250,000 channel handoffs | 16.885 → 17.204 | 179.411 → 182.832 | 250.469 |
| `time`, 200,000 UTC formats | 22.255 → 22.131 | 19.649 → 19.978 | 18.740 |
| `windows`, 10 million process ID calls | 24.806 → 24.711 | windows only | Windows only |
| `winsock`, 750,000 IPv4 address round trips | 90.485 → 89.319 | windows only | Windows only |

The Arch crypt rows use nine December 2 measurements. [Hardware cryptography benchmarks](#native-linux-hardware-cryptography)

The WSL process row uses eleven measurements. Its five-run batch was 42.685 → 73.153 ms, and the baseline and candidate Linux process, filesystem and environment probes had identical binaries.

The archive helper image is 54,144 bytes on Windows and 23,096 bytes on Linux. A program that only imports `archive` and calls none of its functions matches the same program without the import. [Archive API](docs/libraries.md#archive)

The earlier chunked binary I/O change took the 32 MiB workload from 175 → 58 ms on Windows and 147 → 33 ms on WSL against `bf6f416`. Only the filesystem probe executable changed in that run. A separate probe measured two million one-byte calls in each direction. Writes went from 14.67 → 9.32 ms on Windows and 8.07 → 7.73 ms on WSL. Reads went from 6.85 → 6.42 ms and 6.49 → 6.47 ms. The one-byte path accesses the buffer directly to avoid the bulk copy call.

The earlier `find_char` change took the early-match probe from 116 ms to 0.20 ms on Windows and from 119 ms to 0.23 ms on WSL. A match at the end took 346 → 123 ms on Windows and 475 → 119 ms on WSL.

### Discord transport regression

Ran the existing library benchmarks against `9c1d76f` on Windows 11 and Fedora 45 under WSL 2. Values are five-run medians in milliseconds. The HTTP workload measures the existing pipelined loopback server. The crypt workloads check the existing digest and AES-GCM paths after adding Ed25519 verification.

| Workload | Windows before → after | WSL before → after |
|---|---:|---:|
| HTTP loopback | 51.643 → 52.067 | 66.445 → 66.802 |
| SHA-256 | 14.288 → 14.518 | 276.947 → 276.368 |
| AES-GCM | 4.350 → 4.349 | 34.103 → 34.536 |
| Process capture | 209.908 → 210.250 | 78.164 → 68.266 |

The Discord transport fixture uses a generated local TLS certificate and checks a binary PATCH request, WebSocket framing, and Gateway messages. The public Discord Gateway Hello was verified separately on both hosts. Linux requires a libcurl build with WSS enabled. [Discord package](docs/discord.md) · [WebSocket transport](docs/libraries.md#secure-websocket-client)

### Linux AES-GCM phase timings

`rzc benchmarks/gcm_phases.rz -O -o /tmp/gcm-phases` builds a Linux probe that times counter-mode encryption and GHASH plus tag generation separately on a single 8 MiB message. On the same host, nine in-process samples before and after gave medians of **1,046.237 → 21.724 ms** for encryption and **441.383 → 13.626 ms** for authentication. The original 512-message comparison against `a3ef290` included key setup and took 1,476.841 → 38.842 ms on WSL. The Windows AES-GCM probe binary matched byte for byte in that comparison.

Linux records the CPU feature flags during AES key expansion. AES-NI runs the AES block rounds, and PCLMULQDQ multiplies the GHASH polynomial when SSSE3 is also available for bit reflection. The accelerated GHASH uses four 64-bit products and reduces the high half modulo the GCM polynomial. The scalar paths cover CPUs without the corresponding flags. AES key expansion and CBC decryption still use the scalar tables. [Intel feature bits](https://www.intel.com/content/www/us/en/developer/articles/technical/trusted-cpu-feature-detection-library-for-intel-sgx.html) · [GCM definition](https://csrc.nist.gov/pubs/sp/800/38/d/final)

### Linux channel wakeups

The probe now accepts capacity and item count. Build it with `rzc benchmarks/libraries/threads_probe.rz -O -o /tmp/threads-probe` on Linux. Run `/tmp/threads-probe 256 250000` for the default workload. It verifies every received value in order.

The timing columns are seven-run WSL medians with a warm-up and alternating builds. Separate `ptrace` runs count completed `FUTEX_WAIT` and `FUTEX_WAKE` calls across both threads for 10,000 values. `Empty wakes` count syscalls that returned zero, including mutex wakes. Tracing changes scheduling, so use the untraced runs for timings.

In the separate channel-only library run, the default workload took 497.679 → 203.063 ms on WSL and 16.594 → 16.740 ms on Windows.

| Capacity | Timed values | Time before → after | Waits before → after | Wakes before → after | Empty wakes before → after |
|---:|---:|---:|---:|---:|---:|
| 0 | 40,000 | 1,952.216 → 1,969.595 ms | 28,203 → 11,393 | 48,526 → 12,780 | 37,712 → 4,170 |
| 1 | 40,000 | 1,967.056 → 1,955.044 ms | 18,344 → 11,064 | 39,760 → 12,418 | 31,065 → 4,106 |
| 256 | 250,000 | 505.296 → 198.262 ms | 17,723 → 10,798 | 39,572 → 12,386 | 31,293 → 4,955 |
| 4,096 | 250,000 | 486.583 → 181.702 ms | 17,838 → 6,366 | 39,614 → 7,133 | 31,266 → 2,221 |

A condition word stores its futex sequence in the low 32 bits and its registered waiter count in the high 32. The waiter registers and snapshots the sequence atomically while holding the associated mutex, then releases it. A signal seeing a registered waiter advances the sequence before calling `FUTEX_WAKE`. A waiter that arrived at the kernel after the sequence advanced gets `EAGAIN` and rechecks the predicate with the mutex held. A wait releases its registration on every return, including timeout and interruption. Close and wait-group completion publish the predicate under the associated mutex before broadcasting. [Linux futex semantics](https://www.kernel.org/pub/linux/docs/man-pages/book/man-pages-6.17.pdf)

### Quick source review

| Library | What to profile or improve |
|---|---|
| `array` | Radix sort allocates scratch space and builds a histogram for each byte pass on every sort. Separate allocation cost from histogram cost for repeated sorts. [Radix sort](libraries/array/integers/radix_sort.rz) |
| `crypt` | Linux AES-GCM uses AES-NI and carryless multiplication on supported CPUs. The remaining bulk cost includes per-byte buffer work, and the separate P-256 timing review remains open. [Phase timings](#linux-aes-gcm-phase-timings) |
| `filesystem` | Binary reads and writes copy contiguous buffer sections. The portable regression covers buffer boundaries, partial reads, seek and sticky write failures. [Read](libraries/filesystem/file/read_bytes.rz) · [Write](libraries/filesystem/file/write_bytes.rz) |
| `gui` | Linux rendering clears the whole buffer each frame. Add separate tests for full redraws and small updates before attempting less repaint work. [Linux rendering](libraries/gui/render/linux/gui_render.rz) |
| `http` | Static responses read chunks into a temporary buffer and copy them into the response. Benchmark large files and HTTPS handshakes separately from the lightweight route before changing this. [Linux file responses](libraries/http/routing/linux/http_serve_file.rz) · [Windows file responses](libraries/http/routing/windows/http_serve_file.rz) |
| `json` | Object member lookup uses the escape-aware byte loop for plain keys too. Measure that path separately before adding a fast path. [Key matching](libraries/json/strings/json_key_matches.rz) |
| `linux` | Environment lookups scan the original entries on each call. The probe measures that scan and depends on the environment size. [Environment lookup](libraries/linux/environment_value.rz) |
| `math` | The combined benchmark uses `sqrt`, `sin` and `log`. Split those timings and verify numerical error before changing the x87 routines. [Sine](libraries/math/real/sin.rz) · [Logarithm](libraries/math/real/log.rz) |
| `process` | Profile startup, pipe drain and wait separately. Preserve timeout and output limits when changing the capture loop. [Windows process run](libraries/process/windows/process_run.rz) · [Linux process run](libraries/process/linux/process_run.rz) |
| `program` | The Linux small-block allocator uses a global lock. Add a contended allocation probe before choosing an allocator change. [Linux allocator](libraries/program/assembly/linux/allocate.asm) |
| `stdio` | Integer formatting divides by 10 for each digit. Benchmark digit-pair formatting separately from pipe output. [Integer formatting](libraries/stdio/assembly/format_int.asm) |
| `text` | `find_char` used to scan the entire string for its length before searching. A single byte scan now returns as soon as it finds the match or the terminator. [Character search](libraries/text/find_char.rz) |
| `threads` | Linux conditions skip wake syscalls when their registered waiter count is zero. Capacity 0 and 1 still repeatedly hand off between threads. [Channel timings](#linux-channel-wakeups) |
| `time` | UTC formatting emits decimal fields one digit at a time. Measure a fixed-width digit-pair formatter alongside date boundary tests. [Decimal fields](libraries/time/utc/time_put_decimal.rz) |
| `windows` | Native DLL calls make a useful baseline for call overhead. This probe times `GetCurrentProcessId`. [Kernel32 bindings](libraries/windows/kernel32.rz) |
| `winsock` | Address conversion runs in Winsock. The probe checks the native binding and can help verify changes in its callers. [Winsock bindings](libraries/winsock/ws2_32.rz) |

## Arch Linux compiler benchmarks

Measured on native Arch Linux x86-64 on November 29, 2026. Ryzen 7 5700X, Linux 7.3.5-2-cachyos, NASM 3.02, GCC/G++ 16.2.1 and Rust 1.100.0. Times are seven-run medians in milliseconds after one warm-up, with outputs checked against all peers on each run. Razum's compiler source matches `362c186`. Each row compares one set of binaries on the same host.

### Zen 3

| Workload | Razum | C | C++ | Rust | Razum bytes |
|---|---:|---:|---:|---:|---:|
| Collatz | 323.96 | 335.07 | 335.37 | 292.05 | 928 |
| Fibonacci (runtime input 38) | 0.55 | 41.49 | 40.92 | 84.11 | 1192 |
| Integer loop | 48.27 | 87.97 | 88.41 | 55.17 | 1048 |
| Mandelbrot | 56.02 | 203.18 | 204.25 | 202.82 | 1896 |
| Quicksort | 315.43 | 395.85 | 393.94 | 303.15 | 1816 |
| Sieve | 187.22 | 168.61 | 167.34 | 177.33 | 1424 |

### Portable

| Workload | Razum | C | C++ | Rust | Razum bytes |
|---|---:|---:|---:|---:|---:|
| Collatz | 324.50 | 335.31 | 335.28 | 290.33 | 928 |
| Fibonacci (runtime input 38) | 0.61 | 40.77 | 41.56 | 83.11 | 1192 |
| Integer loop | 98.01 | 165.21 | 167.34 | 121.82 | 984 |
| Mandelbrot | 113.60 | 205.17 | 205.96 | 204.03 | 2008 |
| Quicksort | 314.90 | 298.52 | 299.26 | 301.53 | 1816 |
| Sieve | 199.74 | 174.95 | 174.67 | 173.64 | 1424 |

Reproduce the Zen 3 and portable comparisons with `python3 benchmarks/run.py --runs 7 --compare c --compare cpp --compare rust --cpu znver3 -- -march=znver3` and `python3 benchmarks/run.py --runs 7 --compare c --compare cpp --compare rust -- -O`.

## Compiler frontend performance

Measured on native Arch Linux x86-64 with a Ryzen 7 5700X. The lexer harness checks token kind, source bytes, byte positions, nested interpolation parts, integer values, decoded bytes, and exact diagnostics against the C lexer. It matched 1,350 source files and 39 generated fixtures. The lexer-only timing reads 813,488 bytes of bundled library source and scans 179,365 tokens and interpolation parts. Both scanners start with the source in memory. Run `bash tests/test_lexer.sh --benchmark` after `./build.sh`.

| Workload | C lexer | Razum lexer |
|---|---:|---:|
| Tokenize bundled libraries | 39.289 ms | 14.445 ms |
| Check Hello World | 2.877 ms | 2.426 ms |
| Check Learn server | 47.357 ms | 36.327 ms |
| Check Rasm | 14.757 ms | 10.777 ms |

The three `--check` rows include process startup, imports and semantic checks. They use medians of 21 interleaved runs and compare the stage-0 compiler with the seeded compiler. Peak RSS changed from 8,472 to 8,472 KiB for Hello World, 19,600 to 15,512 KiB for Learn, and 8,816 to 8,480 KiB for Rasm. The Razum scanner validates floating-point spelling and range. The production bridge uses the same `strtod` conversion as the C lexer to round those values.

The 64-target manifest fixture used the same Razum driver with both compilers. Over 21 runs, the cold build went from 24.27 to 17.14 ms, the no-op rebuild from 3.79 to 3.77 ms, and the one-file rebuild from 10.70 to 10.56 ms. Exactly one target rebuilt after each edit. Run `python3 benchmarks/run_projects.py build/rz --large --runs 21 --compiler PATH` with each compiler.

## Compiler parser performance

The parser comparison uses the same lexer in both probes and compares syntax trees, source positions, exact errors, and recovery after errors. Run `bash tests/test_parser.sh` after a seeded build. The candidate matched the C parser on 1,382 repository sources, 22 boundary fixtures, and a separate run of 1,200 deterministic mutations of those fixtures. The existing and new compilers also produced 357 byte-identical Windows PE outputs across default, portable optimized, and Zen 3 settings.

| Workload | C parser | Razum parser |
|---|---:|---:|
| Parse and check Hello World | 2.376 ms | 2.436 ms |
| Parse and check Learn server | 36.622 ms | 37.324 ms |
| Parse and check Rasm | 10.914 ms | 11.598 ms |

These are median `--check` times over 21 interleaved runs on a Ryzen 7 5700X under native Arch Linux. Both compilers use the Razum lexer. The Razum parser writes indexed tree nodes, then the bridge builds the C checker records while the checker is being ported. Rasm checking adds 0.684 ms in this run. Peak memory stays within 36 KiB of the C-parser build for all three workloads.

## Compiler build baseline on Arch Linux

These fresh-output measurements are separate from executable runtime. Each column is the median of 21 invocations after one warm-up. Check covers loading, parsing and checking. Assembly text adds code generation and writing the assembly file. NASM starts a separate process with a saved assembly file. Executable is the full compiler command. Each timing includes its own process startup. The executable from direct NASM matches the full compiler output for every sample.

| Source | Mode | Check (ms) | Assembly text (ms) | NASM (ms) | Executable (ms) | Bytes |
|---|---|---:|---:|---:|---:|---:|
| examples/hello.rz | plain | 1.987 | 2.092 | 3.240 | 5.461 | 728 |
| examples/hello.rz | -O | 1.966 | 2.091 | 3.254 | 5.443 | 728 |
| examples/hello.rz | Zen 3 | 1.977 | 2.080 | 3.123 | 5.389 | 728 |
| benchmarks/razum/mandel.rz | plain | 2.029 | 2.251 | 4.196 | 6.532 | 1336 |
| benchmarks/razum/mandel.rz | -O | 2.043 | 2.243 | 5.427 | 7.734 | 2008 |
| benchmarks/razum/mandel.rz | Zen 3 | 1.990 | 2.197 | 4.669 | 6.934 | 1896 |
| website/learn.rz | plain | 40.483 | 48.370 | 1254.833 | 1302.967 | 151888 |
| website/learn.rz | -O | 40.878 | 48.494 | 1271.221 | 1328.901 | 154984 |
| website/learn.rz | Zen 3 | 41.670 | 49.594 | 1281.802 | 1340.270 | 155024 |

Run `python3 benchmarks/run_compiler.py --rzc build/rzc --nasm /usr/bin/nasm`. The reference compiler and driver were built in Release mode from sources at `362c186`. Their SHA-256 hashes are `d2708d3e06289aaebeea20b70077152c284af852d7d6aa21decc41e7c979325c` for `rzc` and `5ab9fa6e33ea75d1ffb3a2d63c9ed224e5562a35a9031267fff72f444f901106` for `rz`. The Arch NASM 3.02 executable hashes to `51959c3d4f1e0d3741c62a52fff4362691182c23222a2e72b9bc66e3a6d02b09`.

### Experimental internal backend

Native Arch Linux on the Ryzen 7 5700X. The two paths are interleaved over 61 fresh-output builds after one warm-up. The internal runs had an empty PATH and an invalid NASM override. Both generated executables produced the same output and exit status for each workload.

| Source | Mode | NASM backend (ms) | Internal backend (ms) | NASM bytes | Internal bytes |
|---|---|---:|---:|---:|---:|
| examples/hello.rz | plain | 5.577 | 2.090 | 728 | 258 |
| examples/hello.rz | -O | 5.469 | 2.037 | 728 | 258 |
| tests/encoder/internal_program.rz | plain | 5.651 | 2.118 | 840 | 330 |
| tests/encoder/internal_program.rz | -O | 5.679 | 2.099 | 840 | 318 |

The original measurement used the explicit prototype. To repeat the comparison with automatic selection, run `python3 benchmarks/run_compiler.py --rzc build/rzc --baseline-rzc build/rzc-stage0 --runs 61`. On Hello World, shortening the forward stdout branch brought the internal image from 262 to 258 bytes. The multi-function program drops another 12 bytes at `-O` as tail transfers fall through into the next function. These are compile-time and code-size measurements for the supported subset.

### Shared Windows and Linux payload

Native Arch, 61 interleaved fresh-output builds after one warm-up, with the same output and exit-status checks.

| Source | Mode | NASM backend (ms) | Internal backend (ms) | NASM bytes | Internal bytes |
|---|---|---:|---:|---:|---:|
| examples/hello.rz | plain | 5.430 | 2.064 | 728 | 260 |
| examples/hello.rz | -O | 5.482 | 2.061 | 728 | 260 |
| tests/encoder/internal_program.rz | plain | 5.687 | 2.170 | 840 | 338 |
| tests/encoder/internal_program.rz | -O | 5.718 | 2.144 | 840 | 326 |

The shared encoder now uses RIP-relative literal addresses. On these samples each load is two bytes larger than the previous fixed low-address form. It avoids a fixed load address in the shared payload. The assembly fixture gives identical bytes when placed at offsets 0 and 19, and its output matched under Wine using the released compiler to build the test.

### Automatic encoder selection

On native Arch, 31 interleaved fresh builds of `examples/hello.rz -O` took 5.644 ms with the NASM-only reference and 2.096 ms with automatic encoder selection. The emitted ELF sizes were 728 and 260 bytes. Both programs produced the same output and exit status.

The cross-built Windows compiler produced a 1,536-byte PE console executable from `tests/encoder/return_program.rz -O`, compared with 452 bytes through the older low-alignment NASM writer. The new PE uses separate executable and writable sections, with 512-byte file alignment. Both files ran under Wine. The new executable was built with NASM unavailable. Native Windows timings remain open.

### Windows literal stdout

The built-in backend generates both UTF-8 and UTF-16 for valid Windows literals up to 8,190 bytes, leaving room for CRLF. The runtime chooses the encoding for the output handle and advances the pointer after a short write. Redirected Hello World and a nested function fixture matched the NASM-built files under Wine, with both plain and optimized builds. The fixture includes an empty string, a supplementary Unicode character and a string with an embedded NUL. The 8,192-byte redirected output limit and both fallback cases passed. Wine's console harness did not expose a reliable console handle, so native `WriteConsoleW` verification remains pending.

The Windows built-in Hello World image is 1,536 bytes versus 1,336 bytes through NASM. It contains separate writable import and executable code sections. Native Windows build timings are pending. On Arch, 31 interleaved fresh `-O` Hello World builds took 2.057 ms with the built-in backend and 5.619 ms with the NASM-only compiler. The Linux image is 260 bytes versus 728 bytes, with matching output and exit status.

### Integer control flow and standalone coverage

On native Arch, the scalar control-flow fixture matched the NASM-only compiler's stdout and exit status. These are medians of 31 interleaved fresh builds using `python3 benchmarks/run_compiler.py --baseline-rzc build/rzc-stage0 --runs 31`.

| Mode | NASM build | Built-in build | NASM ELF | Built-in ELF |
|---|---:|---:|---:|---:|
| Plain | 6.256 ms | 2.157 ms | 1,024 bytes | 574 bytes |
| `-O` | 6.284 ms | 2.189 ms | 1,008 bytes | 570 bytes |

The cross-built Windows compiler produced the same exit status and redirected CRLF output as the legacy path under Wine in plain, `-O` and Zen 3 modes. Native Windows coverage is pending. The x86-64 instruction fixture matches NASM for 36,017 bytes in plain and optimized builds. This includes 32-bit multiplication across all register pairs and stack adjustments at the short and long immediate boundary.

The standalone audit built all 195 Arch cases in a normal environment. With external tools unavailable, 21 executable cases built and 168 required NASM. The three ELF object and three shared library cases also required NASM. The built-in lowering uses stack slots for scalar locals. Runtime performance against the existing register-allocating backend remains unmeasured. [Audit command](docs/codegen.md#built-in-x86-64-backend)

### Encoding existing optimized functions

The existing compiler now sends a subset of its generated scalar x86-64 to the built-in encoder. The regression covers five-argument calls, callee-saved registers, signed division, indexed arrays and the Zen 3 `shlx`, `sarx` and `shrx` forms. All three modes returned 86 with NASM unavailable on Arch and under Wine. All 192 existing Windows executable builds from the operation inventory matched the previous compiler byte for byte under Wine. Native Windows testing remains pending.

On Arch, 31 interleaved fresh builds of the regression used the preceding compiler as the NASM baseline. Both binaries returned the same exit status. These measurements cover compilation and executable size. Runtime speed was not measured.

| Mode | NASM build | Built-in build | NASM ELF | Built-in ELF |
|---|---:|---:|---:|---:|
| Plain | 4.718 ms | 0.845 ms | 888 bytes | 899 bytes |
| `-O` | 5.006 ms | 0.879 ms | 1,008 bytes | 1,023 bytes |

The Arch audit reports 24 standalone executable builds out of 198 total cases. The three extra passes come from the new fixture in plain, `-O` and Zen 3 modes. The earlier corpus still has 168 executable builds, three ELF objects and three shared-library builds that require NASM. [Audit command](docs/codegen.md#built-in-x86-64-backend)

### Native symbols and data layout

The Arch audit passes 27 of 201 cases. The three new standalone builds come from the globals and literal-pool regression in plain, `-O` and Zen 3 modes. The existing 168 executable, three ELF object and three shared-library builds still require NASM. Under Wine, the new PE returned the same status as the NASM reference in all three modes, and the 192 existing builds matched the preceding compiler byte for byte.

On Arch, the median of 31 interleaved fresh builds of `tests/encoder/data_program.rz -O` fell from 4.707 ms to 0.782 ms. Its ELF grew from 5,432 to 9,002 bytes because the writer aligns writable data to a separate page. The writer currently stores zero-filled data in the file. These measurements cover compilation and file size. [Compiler benchmark runner](benchmarks/run_compiler.py)

Both writers use fixed image bases for absolute initial pointers, as the existing console executables do. Code-relative references are resolved against the target's virtual address so PE file padding does not affect them. Data pages have read and write permission. Code pages have read and execute permission. The PE regression checks the section flags and the ELF regression checks the two loadable segments and non-executable stack. Native Windows testing remains pending.

### Native console arguments

The built-in console backend accepts `int main(string args[])` on Linux and Windows when argument initialization is the only bundled runtime unit and the remaining code uses supported instructions. The fixture covers the executable name, an empty argument, a spaced argument, UTF-8 bytes for a supplementary character and invocation without extra arguments. Linux loads the count and vector from the kernel's original stack. Windows reuses the bundled argument parser and its existing quoting rules. [Backend behavior](docs/codegen.md#built-in-x86-64-backend)

The Arch audit passes 30 of 207 cases. The three new successes are the argument fixture in plain, portable optimized and Zen 3 builds. The remaining 171 executable, three object and three shared-library cases require external tools. The full Arch suite passed. The cross-built Windows compiler ran the argument fixture under Wine in all three modes through both backends, and all 195 existing Windows executable cases were byte-identical to the preceding compiler. The PE fixture grew from 1,244 to 2,048 bytes, including separately aligned executable code and import sections. Native Windows verification remains pending.

The Arch timings are the medians of 31 interleaved fresh-output builds after one warm-up, measured from compiler launch. The predecessor used NASM. The candidate built with NASM and the C toolchain absent from PATH.

| Mode | Before | Built-in | ELF size before → built-in |
|---|---:|---:|---:|
| Plain | 4.399 ms | 0.764 ms | 680 → 693 bytes |
| `-O` | 4.333 ms | 0.798 ms | 680 → 693 bytes |
| `-march=znver3` | 4.361 ms | 0.790 ms | 680 → 693 bytes |

### Native buffered output

The generated backend can lower the embedded output routines with scalar instructions, local and global constants, and runtime data definitions. The entry point saves the return code across the flush. The PE import writer keeps the existing slots for simple programs and uses the linker order and a bounded table for general Kernel32 imports.

The fixture prints signed and unsigned 64-bit limits, a Unicode argument and a final string without a newline. It verifies the exact output and status 47 for both backends with a short argument and a UTF-8 argument longer than 64 KiB. The Arch audit passes 52 of 210 cases. There are 152 remaining executable, three object and three shared-library cases. Under Wine, 176 of 195 existing Windows builds were byte-identical and the other 19 moved to the standalone backend with matching stdout and status. The new fixture passed plain, portable optimized and Zen 3 builds. Native Windows console verification is pending.

On Arch, median fresh-output timings from 31 interleaved runs after one warm-up include compiler launch and exclude program execution.

| Mode | Previous compiler with NASM | Built-in | ELF size before → built-in |
|---|---:|---:|---:|
| Plain | 7.100 ms | 2.580 ms | 1,248 → 4,159 bytes |
| `-O` | 7.110 ms | 2.526 ms | 1,224 → 4,159 bytes |
| `-march=znver3` | 7.156 ms | 2.509 ms | 1,224 → 4,159 bytes |

The ELF file includes page alignment between executable code and writable data. The built-in PE fixture is 3,584 bytes, compared with 2,184 bytes through NASM under `-O`.

### Native floating-point output

The generated backend encodes the x87 stack and memory forms used by the existing decimal formatter, plus two- and three-operand immediate multiplication and the optimizer's scalar SSE conversions. The regression compares ordinary, scientific, zero, infinity and NaN output and signed conversions with the legacy build in all three modes.

The Arch audit passes 81 of 213 cases. The remaining cases are 126 executables, three objects and three shared libraries. All 26 Windows corpus builds that moved onto the standalone backend matched the previous compiler's output and exit status under Wine. The other 169 were byte-identical. Native Windows testing is pending.

The medians of 31 interleaved fresh builds on Arch were 7.624 → 2.606 ms plain, 7.454 → 2.628 ms with `-O`, and 7.529 → 2.551 ms with `-march=znver3`. The optimized fixture is 1,728 → 4,184 bytes on Linux and 2,328 → 3,584 bytes on Windows. [Output layout](#native-buffered-output)

### Native relocatable objects

Supported `--object` builds emit `.o` files on Linux and `.obj` files on Windows from the shared payload encoder. They export the functions and data declared in the C header. Cross-section references become ELF RELA or COFF relocation records with matching addend conventions. [System V x86-64 ABI](https://refspecs.linuxfoundation.org/elf/x86_64-SysV-psABI.pdf#page=42) · [Microsoft COFF specification](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#coff-relocations-object-only)

The mixed-language ABI fixture built with NASM unavailable in three modes. A C caller verified register and stack arguments, callbacks, strings and exported data on Arch and under Wine. The built-in encoder also emitted its own object on both hosts without NASM. On Arch, CMake linked a new compiler using that path with NASM disabled, and the linked compiler ran the floating-point output fixture. The full Arch suite passed. All 198 Windows executable builds were byte-identical under Wine. Native Windows testing is pending.

The Arch audit passes 87 of 216 cases. The three object cases pass. The 126 remaining executable cases and three shared-library cases use external tools. Build medians use 31 interleaved `-O --object` compiles after one warm-up.

| Workload | NASM path | Built-in | Object size before → built-in |
|---|---:|---:|---:|
| Mixed-language ABI fixture | 7.109 ms | 1.145 ms | 6,016 → 2,816 bytes |
| Encoder object | 219.729 ms | 13.479 ms | 119,056 → 49,824 bytes |

### Cross-target builds

Both directions produced byte-identical executable and relocatable object fixtures relative to the native-target compiler in plain, portable optimized and Zen 3 modes. The ELF results ran or linked on Arch and the PE and COFF results ran or linked under Wine with LLVM-MinGW. A Linux-host CMake build used the Linux `rzc` to generate the Windows COFF encoder object without NASM. The linked Windows project driver then built and reused a Linux executable. A mixed C and Razum project built from Arch for Windows through the CMake package and ran under Wine. All 198 Windows corpus builds retained their previous bytes. The full Arch suite passed. [Cross-compilation guide](docs/codegen.md#cross-compilation)

Run a 64-executable manifest with a shared module, an empty `PATH` and NASM disabled. These Arch host timings are seven interleaved runs after one warm-up, measured from driver launch. The one-file edit rebuilt one target on both platform paths.

| Target | Cold | No-op | One-file edit |
|---|---:|---:|---:|
| Linux x86-64 | 51.05 ms | 3.32 ms | 4.39 ms |
| Windows x86-64 | 51.54 ms | 3.36 ms | 4.63 ms |

### Native Linux shared libraries

Supported libraries build as ELF `ET_DYN` files without invoking NASM or `cc`. The built-in writer places code and writable data in separate load segments. It supplies exports, a SysV hash table, a SONAME and relative relocations for initialized pointers. Exported data retains protected visibility. The mixed-ABI C caller uses `-fPIC` to access protected data in either backend's output. [ELF dynamic linking ABI](https://gabi.xinuos.com/elf/08-dynamic.html)

The mixed-language fixture linked and ran in a C caller and loaded under `dlopen` on Arch. Windows-host cross-compilation under Wine produced byte-identical ELF files in all three modes. The Windows project driver also built and cached a Linux `.so` with both external tools unavailable. All 198 Windows executable corpus builds were byte-identical. The full Arch suite passed. The Arch audit passes 90 of 216 cases, including all three objects and all three shared-object builds. The 126 remaining executable cases require external tools.

The Arch medians use 31 interleaved fresh builds after one warm-up.

| Mode | NASM and system linker | Built-in | ELF size before → built-in |
|---|---:|---:|---:|
| Plain | 10.443 ms | 1.128 ms | 15,696 → 5,288 bytes |
| `-O` | 11.417 ms | 1.205 ms | 16,632 → 5,288 bytes |
| `-march=znver3` | 11.495 ms | 1.236 ms | 16,632 → 5,288 bytes |

### Native Windows DLLs

The built-in writer uses the shared PE header, separate code and writable data, a sorted export directory and page-grouped base relocations. The generated entry forwards `DllMain` arguments and flushes supported buffered output on detach. These images require neither NASM nor a linker. The build emits the existing C header and `.def` file. [Microsoft PE format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-reloc-section-image-only)

All nine DLL fixture builds passed under Wine. Linux cross-builds produced identical DLL bytes. The Razum and C clients matched existing output. The lifecycle client verified process and thread notifications, dynamic-load state, callback arguments and rejected process attach. Loading two math DLLs concurrently verified initialized strings at distinct load addresses. Of 198 Windows executable corpus cases, 195 were byte-identical and three moved to the built-in backend with matching output. The full Arch suite passed and the Arch audit now passes 93 of 216 cases. Native Windows testing is pending.

The Arch medians for Windows-target DLL production use 31 interleaved fresh builds after one warm-up.

| Mode | NASM path | Built-in | DLL size before → built-in |
|---|---:|---:|---:|
| Plain | 9.714 ms | 2.948 ms | 2,280 → 3,072 bytes |
| `-O` | 9.580 ms | 2.973 ms | 2,304 → 3,072 bytes |
| `-march=znver3` | 9.303 ms | 2.888 ms | 2,296 → 3,072 bytes |

### Native heap allocation

Both backends reject allocation counts whose computed size would exceed the allocator's representable range. The code generator folds constant counts and skips the wide check for small unsigned types. The bundled Linux allocator checks raw bytes before adding its block header and alignment. The built-in encoder handles its zero-filled free-list data, atomic operations and `rep stosb`, as well as the Windows heap imports. [Allocation behavior](docs/language.md#pointers)

The previous compiler allocated a short block for the wrapping count in the regression. Both backends now return `null` for it, negative counts and oversized byte requests. Valid small and large allocations remain zero-initialized. The Arch suite and all three Windows modes under Wine passed. The Arch audit passes 106 of 219 cases. Of 198 existing Windows executable builds, 159 were byte-identical, 29 changed because of the allocation checks and ten moved to the built-in backend. Native Windows testing is pending.

On Arch, the median optimized build of the heap fixture fell from 5.554 to 1.130 ms across 31 interleaved runs. The ELF grew from 1,424 to 4,224 bytes, including separated code and data alignment. The `program` library probe passed and took 1.851 → 1.396 ms over nine measured runs. The same probe under Wine took 15.732 → 15.725 ms including Wine launch.

The legacy Linux object writer puts the allocator lock, cursor and free lists in writable data. The previous NASM shared library crashed when allocation tried to modify that state. Arch C callers passed with both objects and shared libraries in all three modes. Windows DLLs passed both backends under Wine and matched the previous Windows binaries. The Windows-host cross-compiler also emitted byte-identical Linux objects and shared libraries. The optimized `program` probe measured 1.345 → 1.327 ms on Arch and 15.560 → 15.608 ms under Wine including launch, with nine runs each.

### Generated symbol lookup

The built-in backend interns label names and function scopes in a hash table. The insertion list still fixes each label's encoded identity and definition order. The full Arch suite passed, the standalone audit remained at 106 of 219 cases, and all 198 Windows executable builds were byte-identical under Wine. Native Windows verification is pending.

The medians of 31 interleaved Arch `-O --object` builds after one warm-up were 68.158 → 42.031 ms for 1,200 exported functions with two branches each, and 17.655 → 17.663 ms for the encoder object. Peak child RSS was 24,592 → 24,548 KiB and 15,528 → 15,528 KiB respectively. Both workloads emitted identical bytes.

### Directory input invalidation

The compiler records sorted membership for recursive Razum and assembly import trees and for module sibling folders. It records file contents separately. The driver validates each listing once per build and preserves project-wide checks when output came through the legacy backend or the target has explicit prerequisites. The Arch suite passed. Under Wine, a source edit and an assembly file addition each rebuilt only the importing target. All 198 Windows corpus binaries were identical. [Project behavior](docs/projects.md#incremental-builds)

The Arch benchmark used 64 executables with one separate import tree each and seven interleaved runs after one warm-up.

| Build | Before | Directory receipts | Targets rebuilt |
|---|---:|---:|---:|
| Cold | 49.78 ms | 51.58 ms | 64 → 64 |
| No-op | 3.97 ms | 4.93 ms | 0 → 0 |
| One imported-file edit | 50.96 ms | 6.39 ms | 64 → 1 |

### Native Windows import tables

The encoder assigns import slots by DLL and writes a variable-sized section with descriptor, address and lookup tables. It patches RIP-relative call displacements after file and virtual addresses are known. Kernel32-only builds use the fixed layout when the descriptors, slots and names fit. Larger Kernel32-only references use the variable-sized writer. [Microsoft PE import tables](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-idata-section)

The built-in backend compiled the Razum DLL client and a DLL that imports Kernel32 and User32 in all three modes. Linux cross-builds produced identical PE bytes, and the clients ran under Wine without NASM during generation. A test library exported 160 named functions. Its client used an import section larger than 4 KiB and successfully called each function. Of 198 Windows corpus builds, 192 retained identical bytes and six moved to the built-in backend with matching output under Wine. The Windows standalone audit under Wine passes 124 of 246 cases, including all 12 DLL builds and three object builds. The Arch suite passed, and the Arch audit remains at 106 of 219 cases. Native Windows verification is pending.

The Arch medians for an optimized Windows-target math DLL client fell from 11.316 to 2.841 ms over 31 interleaved fresh builds. Its executable grew from 2,708 to 4,096 bytes.

A DLL combining standard input and heap allocation needed 518 bytes of imports. Both backends passed redirected input, allocation, release and end-of-file tests under Wine in plain, optimized and Zen 3 modes. Linux cross-builds produced identical DLL bytes, and all 201 existing Windows executable builds matched the previous compiler. The Windows audit under Wine passes 158 of 261 cases, including all 18 DLLs and three objects. The optimized cross-build took 9.338 → 2.608 ms and grew from 2,208 to 3,584 bytes over 31 interleaved Arch runs. Native Windows verification is pending.

### Freeing non-heap storage

The checker rejects `free` when every reaching origin refers to stack or static storage. It follows known aliases and fields. The non-heap fact survives a join only when both reachable paths establish it. The current raw-pointer rules still apply to unknown origins. The checker adds no runtime instructions. [Pointer rules](docs/language.md#pointers)

The full Arch suite passed. Under Wine, all seven new diagnostics matched, valid heap-release paths ran in three modes, and all 201 Windows executable builds were byte-identical to the preceding compiler. The Arch standalone audit passes 109 of 222 cases. Native Windows testing is pending.

The medians of 31 interleaved Arch `--check` runs were 46.326 → 46.420 ms for `website/learn.rz`, 2.282 → 2.284 ms for `benchmarks/razum/mandel.rz`, and 0.584 → 0.598 ms for the heap-release fixture. Peak RSS stayed unchanged at the reported KiB precision.

### Default encoder bootstrap

The x86-64 build scripts reuse the cached seed, take an explicit compiler through `RZ_SEED`, or build a recovery compiler under the output directory. A seed already at the output path is copied before CMake can overwrite it. The Arch recovery build and the explicit-seed build from a PATH without NASM both produced compilers that ran the checked heap fixture. The full Arch suite passed. The Windows CMake cross-seed path ran under Wine. The native PowerShell bootstrap still needs a Windows run. [Build guide](README.md#build-from-source)

### Native bundled adapters

The encoder accepts supported inline instructions from the embedded standard library. The Linux fixture exercises four- and six-argument kernel calls with anonymous memory mapping and release. The math fixture exercises SSE square root, x87 logarithms, trigonometry, rounding and remainder, and the clock instruction used to seed random values.

The full Arch suite passed. The Linux syscall fixture produced identical bytes from the Windows cross-compiler and ran on Arch. The math fixture matched NASM under Wine in all three modes. Of 201 existing Windows executable builds, 185 were byte-identical and 16 moved to the built-in backend with matching output. The Arch standalone audit passes 131 of 228 cases and the Windows audit under Wine passes 146 of 252. Native Windows verification remains pending.

Arch medians over 31 interleaved optimized builds fell from 9.788 to 3.469 ms for `math_library.rz` and from 5.889 to 2.706 ms for the syscall fixture. Their ELF sizes were 2,704 → 4,184 bytes and 720 → 710 bytes, respectively.


### Native standard input

The encoder handles the bundled line and numeric readers, including x87 conversion of unsigned integer magnitudes. Native ELF objects and shared libraries can link supported runtime units. In the legacy ELF object path, bundled units marked `.data.asm` place mutable stdio state in writable sections. An empty foreign buffer returns without writing to memory or consuming standard input.

The Arch suite passed, including numeric input, line truncation, redirected UTF-8, and a shared-library caller with zero capacity. The standalone audit passes 140 of 234 Arch cases and 155 of 258 Windows cases under Wine. All tested objects, shared libraries and DLL builds were standalone. Both Windows backends passed redirected text and numeric input and the DLL foreign-buffer test in all three modes under Wine. Linux cross-builds produced identical DLL bytes. The wider Windows corpus retained 195 identical builds. Three input programs moved to the built-in backend, and the three legacy builds of the extended library fixture retained matching runtime output. Windows interactive console input remains unverified on a native host.

The Arch compile timings are medians of 31 interleaved runs. The baseline uses NASM. The new build runs with an empty PATH and NASM unavailable.

| Mode | Numeric fixture build before → after | Executable size before → after |
|---|---:|---:|
| Plain | 9.891 → 2.755 ms | 2,320 → 4,125 bytes |
| `-O` | 9.403 → 2.713 ms | 2,312 → 4,125 bytes |
| `-march=znver3` | 9.886 → 2.668 ms | 2,312 → 4,125 bytes |

The Arch `-O` stdio library benchmark measured 3.912 → 3.325 ms over nine runs.

### Compile-time array bounds

Fixed arrays reject an integer index expression when it evaluates outside the array at compile time. The checker uses the existing integer wrapping rules and reports unsigned indices as unsigned values. Its optional evaluation lets runtime operations retain their existing evaluation and trap behavior. [Array bounds](docs/language.md#arrays)

On Arch, the median of 31 interleaved `--check` runs was 43.680 → 43.605 ms for `website/learn.rz` and 2.101 → 2.137 ms for `benchmarks/razum/mandel.rz`. The measurements compare compilers immediately before and after the index check.

### Runtime array bounds

Run `bash tests/test_bounds.sh` on Arch or under Git Bash with a native Windows Python. The regression covers signed and unsigned bad indices, an empty foreign view, nested array access, stores, addresses, both encoders and vector guard fallback. It checks that the optimizer keeps a guard when the loop index can change through an alias. Linux traps with `SIGILL`. Windows raises `0xC000001D`. Raw pointers, C-style strings and pointer lifetimes are still unchecked.

Two Arch probes traversed 8,192 integers 6,144 times, using identical source and `-O --asm` for the before and after compilers. Each loop added `values[i] & 7` and then 1, keeping the SIMD planner out of this scalar comparison. Median elapsed times are from 17 interleaved runs after one warm-up.

| Loop bound | Prior compiler | With bounds checks | ELF byte comparison |
|---|---:|---:|---|
| Array length | 45.649 ms | 45.993 ms | Identical |
| Separate runtime parameter set to the array length | 45.301 ms | 45.619 ms | Includes a check per access |

The standalone build audit still passes 27 of 201 cases, including compiler fixtures with bounds checks. Wine passed the scalar and vector regressions in plain, portable optimized and Zen 3 modes, plus the DLL length checks. Of 192 Windows builds compared with the preceding compiler, 99 were byte-identical and 93 had bounds-related code changes. Native Windows verification remains pending. [Optimizer rules](docs/optimizer.md#what-changes)

### Local reference lifetimes

After type checking, the compiler traces known pointer, string and function-address values to their backing declarations. A by-value parameter's slot lives in the current function. An array or struct parameter's elements belong to the caller. Passing a live local address as an argument still works. Returning that local address or writing it into known longer-lived storage is a compile error.

The original check tracked mutable aliases along straight-line code and dropped those facts at control-flow boundaries. It emitted no runtime instructions. [Current analysis](#reference-provenance-across-control-flow-and-calls)

On Arch, the median of 31 interleaved `--check` runs was 40.566 → 41.347 ms for `website/learn.rz` and 2.096 → 2.071 ms for `benchmarks/razum/mandel.rz`. Under Wine all 11 negative diagnostics matched, and 195 Windows executable builds matched the preceding compiler byte for byte on the same sources in plain, portable optimized and Zen 3 modes. Native Windows verification remains pending.

### Reference provenance across control flow and calls

Possible origins are merged only from paths that reach a join. Loop-carried origins converge before diagnostics are emitted. Struct fields and fixed-array elements are tracked by byte offset so copying one field's local reference does not contaminate a neighboring field. A runtime read from an unaliased fixed array of pointer values considers each possible element. Unknown indexed writes and exposed aggregate aliases can erase field facts.

A worklist infers direct-call return origins, global captures and possible writes into caller-owned storage, including forwarding through recursion. A call substitutes concrete argument origins into the callee’s effects. Known output offsets update the matching slot. An unknown output index records a possible origin across the destination. The pass runs after type checking and emits no runtime instructions. Foreign calls, indirect calls and arbitrary pointer arithmetic leave gaps. [Storage and lifetime](docs/language.md#storage-and-lifetime)

Known allocations have a stable identity within a generation. Re-evaluating an allocation site inside a loop advances the generation and preserves release facts on old aliases. A site retains its newest and previous generation where the same origin can be proven across control-flow joins. Older live aliases may lose their identity. Foreign and indirect calls remain outside this check.

The full Arch suite passed. Under Wine, all 10 new diagnostics and the 11 previous diagnostics matched, and all 195 Windows executable cases were byte-identical to the preceding compiler on the same sources. The standalone build audit remains at 27 of 204 cases. An Arch stress probe copied a local array with 20,000 references and diagnosed an escape through a runtime index. Native Windows testing remains pending.

The median of 31 interleaved Arch `--check` runs was 63.592 → 63.605 ms for `website/learn.rz` and 3.256 → 3.254 ms for `benchmarks/razum/mandel.rz`.

### Heap lifetimes through direct calls

The function summaries record argument reads and releases, including aggregate fields and recursive forwarding. The checker substitutes each effect's origin at the call site. A callee that may replace a field with a fresh allocation or null makes the field's old heap identity unknown after the call. Aliases copied from the field before the call still track the old allocation. The checker follows released scalar parameters across branches and limits tracking of incoming record fields to origins it can resolve at the call site.

The Arch suite passed. Under Wine, the Windows compiler rejected all 12 negative cases without writing a binary and ran the positive fixture in plain, portable optimized and Zen 3 modes. On the existing corpus, 234 Linux-target and 252 Windows-target executable builds matched the previous compiler byte for byte. The new checks add zero runtime instructions. Native Windows testing is pending.

The median of 31 interleaved Arch `--check` runs against `aa916b2` was 42.765 → 44.730 ms for `website/learn.rz`, 2.094 → 2.150 ms for `benchmarks/razum/mandel.rz`, and 2.241 → 2.209 ms for the heap-call fixture.

### Heap factory results

After direct-call effects stabilize, a second worklist starts with pointer-returning functions that allocate. It proves that reachable returns supply a fresh allocation or a literal null and revisits forwarding callers. Each proven call site has its own allocation identity. A conditional return that may use caller-owned or unknown storage keeps the ordinary alias analysis.

The full Arch suite passed. The Windows compiler accepted the positive fixture under Wine in plain, optimized and Zen 3 modes and rejected both negative cases before writing output. The new inference changes only compile-time checks.

### Checked ownership and lexical borrowing

The ownership pass runs after ordinary type checking and reference analysis. It tracks whether each owning local is live or moved at reachable control-flow joins. Loop back edges converge before diagnostics. A move clears the source slot for paths that may still reach its cleanup. Definite moves omit that cleanup. A managed allocation traps if the allocator returns null. Returns preserve their value across any scheduled release operations.

Borrows hold ordinary addresses. A named borrow protects its backing place within its lexical scope, and argument borrows last through evaluation and execution of the call. The checker uses the entire backing local as the unit of exclusivity. Managed pointers cover single plain values. Raw pointers, foreign calls and assembly in checked code require explicit unsafe blocks. Legacy functions remain available for migration.

The full Arch suite passed, and the Windows compiler checked and ran the positive ownership fixture under Wine in plain, optimized and Zen 3 modes. The negative fixtures cover moves, conflicting borrows, unsafe calls and invalid interfaces. An Arch stress run completed 25,000 scoped allocations under a 32 MiB address-space limit.

For the complete change from `f7f5d29`, 234 existing ELF and 252 PE builds were byte-identical across plain, optimized and Zen 3 modes. Median Arch `--check` time over 31 interleaved runs was 44.387 → 43.704 ms for `website/learn.rz`, 2.145 → 2.130 ms for `benchmarks/razum/mandel.rz`, and 2.258 → 2.208 ms for `tests/programs/heap_call_effects.rz`.

The checked library annotations were compared against `861c35d` with seven interleaved portable optimized measurements. Arch math was 82.702 → 82.847 ms and stdio was 3.328 → 3.422 ms. Under Wine math was 113.776 → 113.769 ms and stdio was 15.504 → 15.490 ms including process startup. Both Windows benchmark executables matched byte for byte. Native Windows verification is pending.

A checked two-module `razum.toml` project built and ran for both targets. Editing its imported owner factory rebuilt the dependent executable. A subsequent type error preserved the previous artifact.

### Inferred local storage

The compiler scans the declaration's lexical scope for assignments, address-taking and simple loop updates. The range includes the loop's final update. A one-byte text literal defaults to `char` when its writes fit. For numeric ranges it cannot bound, the checker starts from the known initializer type and uses `long` when it cannot prove the widths of subsequent integer writes. The range scan uses literal guards and a single monotonic step per loop. Symbolic guards and multiple writes in a loop can require a wider type. [Language rules](docs/language.md#inferred-local-declarations)

Stack-resident inferred integers use aligned one-, two- or four-byte slots where possible. Functions with inline assembly keep regular slot spacing so the existing assembly frame layout is preserved. Register-allocated locals use the existing register allocator. The CLI test confirms adjacent byte locals are one byte apart.

The Arch suite passed. The cross-built Windows compiler passed the inferred-local and lifetime fixtures under Wine in plain, optimized and Zen 3 builds. The Linux and Windows compilers produced identical optimized ELF and PE outputs for the positive fixture. Native Windows testing is pending.

The median of 31 interleaved Arch `--check` runs was 42.325 → 42.889 ms for `website/learn.rz` and 2.108 → 2.086 ms for `benchmarks/razum/mandel.rz` against `d5f4539`.

### References retained by direct calls

Function summaries record which parameters flow into global storage, including stores through known global fields and copies from local aggregates. Calls substitute the caller's argument origins. The existing worklist propagates changes through direct call chains and recursion. The reporting pass checks calls in reachable statements, including conditions, short-circuit expressions and loop tests. These checks emit no runtime instructions. Indirect destinations, aggregate fields read through by-reference parameters, inline assembly and foreign or indirect calls remain outside the inference. [Language rules](docs/language.md#storage-and-lifetime)

The full Arch suite passed. Under Wine, the eight new diagnostics and all 11 original local-escape diagnostics matched, and 198 Windows executable builds were identical to the preceding compiler. The Arch standalone audit passes 84 of 216 cases, including the new positive fixture in three build modes. Native Windows testing is pending.

Arch medians from 31 interleaved `--check` runs were 42.338 → 43.589 ms for `website/learn.rz`, 2.207 → 2.239 ms for `benchmarks/razum/mandel.rz`, and 2.113 → 2.187 ms for the positive retention fixture.


### Compact Linux executables

The generated ELF executable aligns writable data to eight bytes on disk. Its data offset and virtual address are congruent modulo 4 KiB. The data mapping starts on a virtual page after the last code page, so Linux can map a shared file page privately with read-execute and read-write permissions at distinct addresses. [ELF program loading](https://gabi.xinuos.com/elf/08-pheader.html)

| Fixture | Arch native `-O` size before → after | Compile median before → after |
|---|---:|---:|
| Numeric standard input | 4,125 → 2,453 bytes | 2.708 → 2.711 ms |
| Initialized globals and data pointers | 9,002 → 5,482 bytes | 0.739 → 0.747 ms |
| Heap allocator | 4,224 → 1,568 bytes | 0.946 → 0.932 ms |

Build times use 31 interleaved runs with NASM unavailable. The Arch suite passed. The Windows-host cross-compiler under Wine emitted identical Linux binaries for all three fixtures in plain, optimized and Zen 3 modes. An Arch process showed separate private RX and RW mappings of the boundary file page. All 201 Windows-target corpus builds matched the previous compiler byte for byte.


### Generated small integer operations and lookup tables

The encoder emits the x86 byte and operand-size-prefixed word forms for unary integer operations. Numeric lookup tables generated inside functions are emitted as little-endian 64-bit values. The lookup label stays inside the function scope so optimizations can reach it with a relative address.

The standalone audit passes 147 of 234 Arch cases and 165 of 261 Windows cases under Wine. The 201-build Windows comparison retained 194 identical outputs. Seven moved to the built-in path and matched the NASM versions at runtime. The three affected sources matched their Linux-host cross-builds in all compiler modes. Native Windows verification is pending.

Build timings are medians of 31 interleaved Arch runs. The previous builds invoked NASM for these optimized fixtures.

| Optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Arrays and structs | 11.016 → 3.332 ms | 3,864 → 3,977 bytes |
| Optimizer semantics | 8.958 → 3.036 ms | 2,552 → 2,635 bytes |
| Fibonacci | 6.720 → 2.546 ms | 1,208 → 1,281 bytes |


### Generated packed SSE2

The encoder handles the compiler's packed integer and double SSE2 instructions, immediate shifts and shuffles, and MXCSR save and restore forms. The compiler's inline vector constant tables are encoded with 16-byte virtual alignment and 32- or 64-bit little-endian lanes. This enables portable optimized integer reductions and masked double loops on both hosts. See [Generated Zen 3 AVX2](#generated-zen-3-avx2) for the later Zen 3 coverage.

The standalone audit passes 150 of 234 Arch cases and 168 of 261 Windows cases under Wine. The three newly standalone Windows builds matched NASM output under Wine and the remaining 198 corpus executables retained identical bytes. Cross-compiles matched byte for byte in both directions. Native Windows verification is pending.

Build timings are medians of 31 interleaved Arch runs. The previous builds invoked NASM for these optimized fixtures.

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Integer loop | 5.692 → 2.218 ms | 984 → 1,073 bytes |
| Mandelbrot | 8.038 → 2.396 ms | 2,008 → 2,096 bytes |
| Loop optimization fixture | 16.961 → 3.343 ms | 5,488 → 5,683 bytes |


### Generated Zen 3 AVX2

The encoder emits 128- and 256-bit VEX forms for generated broadcasts, packed arithmetic, shuffles, comparisons and lane extraction. It selects a two-byte VEX prefix where the opcode map and register fields permit it. The encoder records 32-byte code alignment in ELF and COFF objects containing aligned vector constants. [Intel instruction-set reference](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)

The standalone audit passes 153 of 234 Arch cases and 171 of 261 Windows cases under Wine. Three newly standalone Windows builds matched NASM output under Wine. The other 198 corpus executables retained identical bytes. Cross-compiles matched byte for byte in both directions. C callers linked the native ELF and COFF objects and verified 800 input sizes on Arch and under Wine. Native Windows verification remains pending.

Build timings are medians of 31 interleaved Arch runs. The previous builds invoked NASM for these Zen 3 fixtures.

| Zen 3 build | Before → after | Executable size before → after |
|---|---:|---:|
| Integer loop | 5.888 → 2.218 ms | 1,048 → 1,105 bytes |
| Mandelbrot | 6.961 → 2.213 ms | 1,896 → 1,976 bytes |
| Loop optimization fixture | 15.690 → 3.319 ms | 5,704 → 5,947 bytes |


Forward branch sizing accounts for up to 31 bytes per 32-byte alignment directive. The regression places unconditional and conditional targets beyond short branch range with only eight intervening entries. Both branches encode and resolve correctly. The Arch suite and Wine probe passed, all 201 Windows corpus artifacts retained identical bytes, and standalone coverage stayed at 192 of 234 on Arch and 228 of 261 under Wine after the intervening text runtime change.

### Native text and filesystem runtime

Bundled text adapters use extended byte registers and the encoder can copy buffered data with `rep movsb`. The JSON string scanner uses packed byte comparison and a bit scan. Linux native executables compute the environment vector from the process stack before reserving call space. ELF library builds that require this startup ABI keep the existing diagnostic.

The standalone audit passes 192 of 234 Arch cases and 228 of 261 Windows cases under Wine. Filesystem, binary buffers, text and JSON fixtures match NASM runtime results in all three modes. Tested Windows and Linux outputs match their cross-compiled counterparts. The Windows comparison retained 144 identical executables. Of the 57 builds that moved to the encoder, 54 matched the previous runtime result. The three Windows multi-socket wait runs timed out under Wine. A separate baseline and candidate run reproduced the timeout for the 192-peer plain build and for a reduced 16-peer fixture in all three modes. The full fixture passed on Arch. Native Windows verification is pending.

Build timings are medians of 31 interleaved Arch runs. The previous builds invoked NASM for these optimized fixtures.

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Text library | 12.717 → 3.350 ms | 4,000 → 4,141 bytes |
| Binary file buffers | 20.645 → 7.200 ms | 6,664 → 6,854 bytes |
| Portable filesystem | 49.757 → 8.640 ms | 16,056 → 16,462 bytes |
| JSON library | 69.888 → 8.777 ms | 20,712 → 21,577 bytes |


### Native thread and channel runtime

The encoder emits the x86 LOCK prefix for the bundled atomic increment, decrement, exchange-add and compare-exchange operations. On Linux it also encodes the clone entry routine. Windows keeps its existing system imports for thread startup and synchronization.

The standalone audit passes 204 of 234 Arch cases and 231 of 261 Windows cases under Wine. Thread and channel stress tests and the 40,000-line parallel output test match the NASM path in all three modes. Tested cross-builds produced identical bytes. C callers loaded the native ELF shared library and Windows DLL, started two workers through an exported function and verified the joined result. Of the 201 existing Windows executables, 198 were byte-identical and the three channel builds moved to the built-in path with matching output under Wine. Native Windows verification is pending.

Build timings are medians of 31 interleaved Arch runs. The previous builds invoked NASM for these optimized fixtures.

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Threads and channels | 27.932 → 7.573 ms | 10,024 → 10,251 bytes |
| Parallel output | 15.941 → 6.099 ms | 3,760 → 3,904 bytes |
| Linux channel wake | 23.154 → 7.277 ms | 7,400 → 7,607 bytes |

The nine-run threads workload took 259.069 → 262.315 ms on Arch and 163.906 → 163.916 ms under Wine including launch.


### Native byte arithmetic and buffer operations

The encoder emits byte-sized AND, SUB and XOR with register, memory and immediate forms generated by the compiler. It also encodes repeated 32-bit moves and stores used by the bundled offscreen graphics routines.

The standalone audit passes 213 of 234 Arch cases and 240 of 261 Windows cases under Wine. Ed25519 verification, the local DNS fixture, and offscreen rendering matched the NASM path in all tested modes on both platforms. Cross-builds matched byte for byte. Of 201 existing Windows executables, 192 retained identical bytes and the nine builds that moved to the encoder matched runtime output under Wine. The Arch suite and separate Wayland and X11 tests passed. Native Windows verification is pending.

Build timings are medians of 31 interleaved Arch runs. The previous builds invoked NASM for these optimized fixtures.

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Ed25519 signatures | 81.742 → 20.786 ms | 32,088 → 32,709 bytes |
| Local DNS | 118.259 → 22.339 ms | 26,448 → 27,409 bytes |
| Linux offscreen graphics | 267.340 → 29.493 ms | 76,880 → 78,060 bytes |


### Native Linux hardware cryptography

The encoder emits CPUID, legacy opcode maps for AES-NI and PCLMULQDQ, packed shifts and shuffles, and inline byte tables. The Linux GHASH source spells out its three reflection sequences, so both assemblers consume the same instructions. The GCM test verified the AES and GHASH feature flags and compared accelerated and scalar results for all three key sizes and the boundary lengths in the fixture.

The standalone audit passes 222 of 234 Arch cases and 240 of 261 Windows cases under Wine. Linux crypto, hardware GCM and PFX outputs matched NASM, and the Windows-host cross-compiler emitted identical Linux executables in all three modes. All 201 Windows corpus executables remained byte-identical. The Arch suite and separate Wayland and X11 tests passed. Native Windows verification is pending.

Build timings are medians of 31 interleaved Arch runs. The previous builds invoked NASM for these optimized fixtures.

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Crypto library | 236.106 → 25.455 ms | 60,408 → 61,620 bytes |
| Hardware GCM | 32.970 → 7.297 ms | 11,064 → 11,408 bytes |
| PFX load | 279.439 → 29.137 ms | 77,616 → 78,935 bytes |

Nine-run runtime medians on Arch were 277.449 → 281.609 ms for SHA-256 and 35.605 → 34.436 ms for AES-GCM. Under Wine, including launch, SHA-256 took 31.716 → 31.684 ms and AES-GCM took 15.566 → 15.578 ms. The Windows benchmark binaries were byte-identical.


### Native HTTP and HTTPS servers

The encoder handles the bundled Linux interrupt trampoline and the SSE2 byte and word unpack forms used in request parsing. Plain HTTP and the HTTPS server fixtures build directly on both targets. The native server passes TLS 1.2 and 1.3, uploads, downloads, keep-alive and shutdown on Arch. The full Arch suite also verifies HTTP, Ctrl+C and the learning site.

The audit passes 228 of 234 Arch cases and 246 of 261 Windows cases under Wine. Three Windows HTTP builds matched the normal test and NASM outputs in isolated runs. The other three transitions were the learning site, which started and served its health endpoint under Wine. The remaining 195 Windows corpus outputs were byte-identical. Both hosts emitted identical TLS server bytes in each optimization mode. Wine returns the same startup failure for both Windows HTTPS paths. A native Windows TLS handshake is pending.

These portable optimized builds use medians of 15 interleaved Arch runs.

| Fixture | NASM → built-in compile time | Executable size before → after |
|---|---:|---:|
| Linux HTTP server | 1,435.411 → 57.750 ms | 171,768 → 174,934 bytes |
| HTTPS server | 1,211.663 → 52.819 ms | 156,872 → 159,802 bytes |
| Learning site | 1,407.358 → 62.855 ms | 160,048 → 163,356 bytes |


### Native embedded helper payloads

Native code generation writes the Linux HTTPS and target archive payloads as raw data and emits an accessor with the payload address and exact byte count. A Linux compiler built without the optional HTTPS helper still generates the unavailable-backend path. Cross-target requests for helpers absent from the host compiler keep their existing diagnostics.

The Arch and Windows compiler builds accepted foreign helpers through CMake. The archive cross-builds in both directions and the Windows-to-Linux HTTPS build embedded the expected bytes exactly once on both encoding paths. Linux executables produced by the Windows compiler under Wine created ZIP files and performed certificate-verified HTTPS on Arch. The archive executable built for Windows launched under Wine. Windows archive round trips still need native Windows. Arch tests passed with the foreign archive helper configured. CMake rejected an ELF file supplied as the Windows helper. [Configuration](docs/codegen.md#cross-compilation)

The Arch HTTPS client passed trust, hostname, binary body, limit and timeout checks. The Arch archive probe passed ZIP, TAR, GZIP, 7z and RAR checks. Linux native executables contained byte-identical copies of the helpers. The Windows archive executable contained the matching PE helper in all three modes. Wine returned the same unavailable-backend result for the NASM and native GZIP builds. All 201 Windows corpus executables remained byte-identical. Standalone audit counts stayed at 228 of 234 on Arch and 246 of 261 under Wine. Native Windows archive verification is pending.

| Portable optimized build | NASM → built-in compile time | Executable size before → after |
|---|---:|---:|
| Linux HTTPS client | 110.624 → 36.424 ms | 37,896 → 38,319 bytes |
| Linux archive probe | 111.556 → 8.530 ms | 40,736 → 41,182 bytes |

Timings are medians of 31 interleaved Arch builds.


### Native Windows imported function pointers

Generated PE code can load a function pointer from the import address table. The image writer patches calls and loads using the import index and the final thunk address. The compact layout already has fixed slot addresses and uses the ordinary RIP-relative load form.

The three Windows callback builds matched NASM output under Wine and the remaining 198 corpus executables retained identical bytes. A C caller loaded a Razum DLL and verified a function passed through its imported pointer. The callback executable and DLL both matched their Linux cross-builds byte for byte in all three modes. The Arch suite passed. The audit passes 228 of 234 Arch cases and 249 of 261 Windows cases under Wine. Native Windows verification is pending.

The optimized Windows callback build on Arch took 14.795 → 6.327 ms over 31 interleaved runs. The executable grew from 4,312 to 5,632 bytes.


### Native user assembly

The compiler admits a checked instruction subset in source blocks and imported assembly units. Scoped numeric inline definitions build natively. The regression compares case-sensitive definitions and redefinitions across blocks with NASM in all optimization modes. Arch and Wine runs agree, and the Windows outputs produced on the two hosts are byte-identical. Definitions can stay active through the end of the assembly stream. Unsupported instructions or macro names that overlap separately emitted runtime assembly still use the fallback. The prior output is preserved if that build fails. Additional preprocessing and unsupported directives or instructions continue through the fallback.

Numeric `db`, `dw`, `dd` and `dq` in inline and imported assembly emit the same bytes as NASM. Both fixtures ran in all three optimization modes on Arch and under Wine, and the cross-build and Windows compiler produced matching PE images. Long and raw-byte Windows string literals use the generated-code path if the specialized print path declines them. Both paths can encode natively.

Local labels can be reused in distinct function scopes. Tests exercise direct forward and backward jumps and imported assembly in all optimization modes on Arch and under Wine. Labels can share a line with an instruction, including substituted macro-local labels. Imported data units split a same-line label and statement after section routing. Native label definitions that collide with stack slot names still fail.

64-bit memory addresses can use a scaled index without a base, a literal address, or a register base and scaled index in either order. The encoder emits the mandatory four-byte displacement for base-free SIB addresses. Where the multiplier and NASM hints permit it, it uses the same register as both base and index to shorten the encoding. A plain index can move to the base field when it names the stack pointer. The fixture matched exact NASM bytes and execution on Arch and under Wine in all three modes. Its optimized Arch build took a median 3.464 ms through NASM and 0.693 ms through the native encoder over 40 interleaved runs. The emitted images were 368 and 386 bytes.

Displacement overrides inside a memory operand select a byte or doubleword even for zero. The bridge preserves the fixed-size path for absolute and RIP-relative addresses. Positive symbol indexes identify relocations, and negative values communicate address-size and displacement-width overrides without changing the instruction record size. An address formed from 32-bit registers uses 32-bit wrapping arithmetic and a leading `67` prefix before LOCK, operand-size and vector prefixes.

The scalar encoder distinguishes the legacy high-byte registers `ah`, `ch`, `dh`, `bh` from the REX-only low-byte registers `spl`, `bpl`, `sil`, `dil`. It rejects an instruction that combines a high-byte register with a REX-only operand, a 64-bit destination or an extended address register. The C bridge uses spare address-index values to request a bare REX prefix while retaining the existing relocation fields. All 1,432 tested register, immediate, addressing, atomic and condition forms matched NASM bytes. [Intel register operands](https://cdrdv2-public.intel.com/843827/253665-sdm-vol-1-dec-24.pdf#page=83)

`push` uses the sign-extended byte encoding when the immediate fits the selected operand size. `strict word` forces the 16-bit immediate and `strict qword` forces the sign-extended 32-bit immediate. Memory operands default to qword and use the register-free and indexed address forms available to other scalar instructions. The stack fixture verifies both immediate size boundaries and memory operations based on `rsp`.

The implicit-operand string instructions emit byte, word, doubleword and quadword forms where the CPU defines them. A word override precedes the repeat prefix, and REX.W follows the repeat prefix. An Arch differential checked all 156 combinations against NASM. The runtime fixture verifies copy, fill, compare, search and load operations in all three modes on Arch and under Wine.

Atomic instructions infer a memory operand's width from its register argument. Paired compare-and-exchange selects the eight- or sixteen-byte form from the mnemonic and preserves the optional LOCK prefix. Register exchanges with the accumulator use the short form when the result is equivalent. The encoder retains `87 c0` for `xchg eax, eax` because it clears the upper half of `rax`. The 376-case differential covered widths, memory operands and extended registers.

Locked arithmetic and bitwise updates share the scalar opcode table. For 16-, 32- and 64-bit operands the encoder uses the sign-extended byte encoding when the immediate represents the same value at the destination width. A 308-case differential matched NASM across every operation, and the runtime fixture checks carry-in and the compact-width boundaries.

Bit tests and updates accept immediate and register indexes. The regression checks carry flags, register bit clearing and memory indexes that select a bit in the next quadword. A locked update against a RIP-relative data symbol verifies that the relocation accounts for the byte immediate following the displacement. The section fixture clears an initialized high bit so a wrong relocation changes the result when calling the exported function.

Word conditional moves retain the upper bits of the destination register when taken. The fixture checks the operand-size override with memory and extended registers. Memory destinations for condition-byte stores imply a byte when the operand omits a size.

Word register results use the operand-size prefix for sign and zero extension and effective-address calculation. The shared register-result encoder keeps address-size and operand-size overrides independent. The regression checks that writing a word leaves the upper bits unchanged.

The integer operand parser accepts NASM radix markers and underscores, including 64-bit binary suffix literals. In a 986-token differential check, every one of the 234 forms accepted by the native parser emitted exactly the same bytes as NASM. The runtime and data fixture passed in all optimization modes on Arch and under Wine.

The native include path accepts up to 64 nested files and 16 MiB of included text per stream. It resolves paths relative to the compiler's working directory and records absolute paths so incremental builds can start from a project subdirectory. Imported assembly resolves includes in selected units after finding an explicit `rz@` entry in the unit. Included fragments can refer to other assembly entries. The project fixture checks incremental builds, missing and cyclic includes, output collisions, and NASM runtime parity.

The preprocessor matches macro-existence conditions and integer expression conditions, including nested branches and conditionally opened includes. A space-separated name list matches when any listed single-line macro exists. A negated condition opens only when all names are absent. It checks conditional nesting independently within each include. Definitions in active branches and includes stay visible to later linked assembly units until they are undefined or the stream ends. To guard an include, define its guard name inside the active `%ifndef` branch. The overlap check for separately emitted runtime text matches complete tokens and skips quoted text and comments. The native preprocessor expands object-style register and expression aliases recursively and selects single-line parameterized definitions by arity. Calls can supply memory operands or expand into a complete instruction. Recursive definitions and other unsupported expansions use the legacy path. Multiline macros with fixed, ranged and greedy arguments keep their definitions in emitted order across linked units and can call other macros. Each expansion gets unique macro-local code labels. Macro defaults capture single-line replacements at definition time. Supplied arguments replace their corresponding defaults by position. Each invocation evaluates its own balanced conditional branches before linking. Nested repetition, early exits and signed parameter rotation work within native expansion limits. Braced parameters join adjacent text and expand forward or reverse argument ranges. Explicit token pasting expands operands, joins them, then expands any resulting macro names. Multiline invocation chooses the newest matching spelling and arity range. `%imacro` matches calls without ASCII case sensitivity. `%ifmacro` tests the spelling used in the definition. `%unmacro` and `%unimacro` remove an exact arity specification for their matching definition type. The `%defstr` family expands macros before quoting their tokens. This expansion preserves punctuation adjacency, whitespace inside quotes, and a final separator left by an empty replacement. String tokens generated by macros use the preprocessor's quote and escape rules so a subsequent `%defstr` sees the same spelling as in NASM. The 780-case differential covers empty replacements, calls, quoting, context names, and control escapes. `%deftok` decodes the first expanded string, ends the token sequence at an unquoted semicolon, and installs it as an ordinary delayed macro. Decoded line breaks and NUL bytes cannot create extra source lines. The 395-case differential covers macro-supplied literals, contextual and insensitive names, whitespace, comments, and quoted content. Alias definitions keep a separate name table so `%undef` follows the target and `%undefalias` removes the alias itself. Contextual targets are resolved from the active context. The number of alias entries bounds the chain length. Longer chains indicate a cycle. A 384-case differential covers chains, target assignment, suspension, removal and contextual names. The 1,080-case differential covers overlapping ranges, different spellings and removals. [NASM multiline removal](https://www.nasm.us/doc/nasm05.html#section-5.6.12) The project fixture confirms that creating an inactive include does not change a native target's cache hit.

Multiline existence tests compare overlapping argument ranges. Token identity conditions compare individual tokens, ignore surrounding whitespace and preserve delimiters in quoted strings. Backtick string tokens compare their decoded bytes, including embedded zero bytes. Instruction operands and integer expressions pack up to eight character bytes in little-endian order using the same escape decoder.

Single-operand token conditions expand their macros before classification. `%ifnum` checks the first token after leading signs. A sign counts as a separate token for `%iftoken`. Integer and floating-point tokens stay distinct even though both count as one token when unsigned. The native fixture also skips a missing include in a false token branch.

Preprocessor keywords use ASCII case-insensitive matching. `%idefine`, `%ixdefine` and `%iassign` opt into case-insensitive single-line macro names. Formal names remain case-sensitive. If sensitive and insensitive definitions overlap, lookup takes the newest matching definition of the requested arity. `%undef` removes all matching definitions and accepts a missing name. Removing a definition or popping a context preserves the order of the remaining entries. The listing preserves directive spelling.

`%xdefine` expands and captures its replacement before installing the new definition. A self-reference during redefinition reads the previous value. Unresolved names remain available for expansion at invocation. In a parameterized capture, formal names shadow same-named definitions and receive their arguments at invocation. An explicit paste involving a formal uses its written identifier at capture time.

The preprocessor carries the context stack across selected assembly units in link order. Push, pop and rename affect the current assembly stream, including directives issued by a multiline macro. Context names are compared without ASCII case sensitivity. Context-local labels keep a unique scope identifier through a rename and can refer to an ancestor scope with extra dollar signs. Single-line macros can define, update, test or remove a name in the current context or an ancestor through its dollar-sign prefix. Closing a context discards its definitions. A context-local reference in a deferred `%define` replacement is resolved at the point of use, including when an inner context invokes a macro defined in an ancestor. `%xdefine` and multiline defaults capture currently defined references and leave undefined references available for later expansion.

`%strlen`, `%strcat` and `%substr` expand their operands before reading strings and store the result as a single-line macro. `%istrlen`, `%istrcat` and `%isubstr` make the result name case-insensitive. Length and offsets count decoded bytes, including zero and UTF-8 bytes. The differential covers 280 length and substring cases. The binary inclusion fixture builds an escaped filename from pieces and verifies its project receipt on Arch and under Wine. [NASM string directives](https://www.nasm.us/doc/nasm05.html#section-5.4)

Single-line replacements and arguments and multiline arguments and defaults preserve quoted text. Commas and semicolons inside the quotes remain part of the operand. Formal names expand only outside quoted spans. Text and binary inclusion expand a macro path before recording the resolved file as a target input.

A text include invoked from a multiline macro expands the path with the caller's positional arguments and processes the loaded file in the existing definition scope. The file has its own conditional scope. Nested includes and repetitions share the stream's depth and byte budgets, including when a macro enters the file.

`times` accepts nonnegative integer expressions. It repeats the complete data operand list or parses a single instruction once and repeats its encoded instruction records. A synthetic label for a branch to `$` is emitted once at the beginning of the line, so every repetition targets the same address. A zero count still validates the instruction and symbol references. Code literals and repeated instructions are capped at 65,536 per directive. Initialized data uses the existing image size limit. In 40 interleaved Arch runs at `-O`, a fixture with `times 8000 nop` took 7.013 ms and 8,224 bytes through NASM, and 1.043 ms and 8,210 bytes natively.

The assembly string decoder preserves raw bytes in single and double quotes. Backticks accept control characters, byte escapes and Unicode escapes. The NASM 3.02 differential covers braced numeric escapes and the legacy Unicode encoder's extended forms. In wider data directives the encoder pads each string independently to a multiple of the operand width. Empty strings emit no bytes. The shared assembly scanner keeps comment and operand delimiters inside quoted strings intact.

Binary inclusions retain bytes in the assembly input list and reference their slice during native emission. A same-line label is emitted before the internal slice marker. This preserves relocations to labeled bytes in code and initialized sections. Both text and binary inclusions decode backtick filenames before resolving and recording the absolute path. A project cache hashes the source file independently for every target that includes it.

Explicit code alignment works up to 4096 bytes. Forward branch selection includes each alignment's maximum padding, and ELF and COFF objects retain the alignment in their text section metadata.

Initialized sections also support explicit alignment through 4096 bytes. `section NAME align=N` raises the alignment of the whole built-in section and does not pad at the directive. Redeclarations keep the largest request. Use `align` or `alignb` to pad at the current position. ELF and COFF retain the requested section alignment for the linker. The alignment fixture covers `.text`, `.data`, `.rodata` and `.bss` in executables, DLLs, shared objects and objects. Standard section declarations accept compatible ELF and COFF qualifiers in any order, including alongside a macro-expanded `align=` value. Permission overrides, custom names and conflicting alignment attributes still use the legacy assembler. [NASM section alignment](https://www.nasm.us/doc/nasm09.html#section-9.1.2)

In 41 alternating Arch `-O` runs before and after the section alignment change, median compile times were 3.437 and 3.394 ms for arrays and structures, 2.663 and 2.606 ms for Mandelbrot, and 65.068 and 65.347 ms for the learning site. The three outputs matched byte for byte.

Explicit short and near branches retain their requested widths. A short branch that is out of range rejects native output before publication. Register and memory jumps use the x86-64 indirect encoding.

The counter branch opcodes use a signed-byte displacement. Their patch position includes the address-size prefix, so `jecxz` and `a32 loop` calculate the destination from the end of the three-byte instruction. The fixture verifies the endpoints −128 and +127, backward branches, current-address targets and rejection at +128 without replacing the existing output.

Mixed-case instruction parsing avoids copying lowercase register tokens. Across 51 interleaved optimized builds on Arch, the median was 2.628 to 2.606 ms for Mandelbrot and 3.361 to 3.292 ms for the arrays and structures fixture. These timings describe the two workloads measured.

User assembly reaches the same instruction and operand checks as generated code. Scalar, SSE, AVX and x87 fixtures compare encoding bytes and runtime effects. The AVX fixture checks bytes without executing them.

`bswap` encodes 32- and 64-bit registers and expands the NASM aliases `bswap ax`, `bswap cx`, `bswap dx` and `bswap bx` to high/low byte exchanges. `movbe` uses the legacy `0F 38` opcode map for 16-, 32- and 64-bit register-to-memory moves in both directions. All 804 tested forms matched NASM bytes. ELF and COFF fixtures verify relocations for RIP-relative operands. [Intel MOVBE reference](https://www.intel.com/content/dam/www/public/us/en/documents/manuals/64-ia-32-architectures-software-developer-vol-2b-manual.pdf#page=55)

Fixed-opcode forms include register sign extension, flag stack operations, `rdtscp` and `lfence`, `mfence` and `sfence`. Three-byte forms use two literal records and match the NASM byte sequence. [Intel RDTSCP reference](https://cdrdv2-public.intel.com/671200/325462-sdm-vol-1-2abcd-3abcd.pdf#page=1778) The encoder writes `ret imm16` with its unsigned stack-cleanup operand.

The x86 BMI2 encoder supports register and memory forms for bit deposits and extracts, high-bit clearing, multiplication, rotations and variable shifts. All 4,290 instruction forms in the differential matched NASM bytes. The `rorx` object fixture checks the RIP-relative addend with an immediate byte after the displacement. [Intel BMI2 instructions](https://cdrdv2-public.intel.com/851056/253665-087-sdm-vol-1.pdf#page=124)

`crc32` uses the source width to select NASM’s canonical form, including a byte default for unsized memory and a combined `0x66` and `0xf2` prefix for word sources. The differential covers 3,232 register and memory forms. Arch and Wine checked a sequence of CRC-32C values against a reference computation. ELF and COFF objects preserve the relocation of a RIP-relative word operand. [Intel CRC32 reference](https://cdrdv2-public.intel.com/874240/325462-090-sdm-vol-1-2abcd-3abcd-4.pdf#page=905)

For Linux executables, the native encoder sets the writable ELF segment's memory size to include the imported `.bss` and leaves the file size at initialized data. A 2 MiB reservation fits in a file under 4 KiB. NASM listing output uses separate file and memory endpoints. Native PE executables and DLLs use a separate writable `.bss` section with no backing bytes. Both PE import layouts and the corresponding NASM listing ran under Wine. Native ELF shared libraries map `.bss` separately and keep the initialized data, dynamic tables and relocations at the following virtual addresses. Native ELF and COFF objects retain separate BSS sections and section-relative relocations. C callers linked by the system ELF linker and the MinGW COFF linker verified zero-initialization, writes and initialized data.

BSS alignment advances the virtual address without adding file bytes. Objects carry the requested section alignment through to the linker.

Linux executable output uses a separate read-only ELF load segment for imported integer tables. The bytes are packed next to code on disk and start on a separate mapping in memory. NASM listing output retains the legacy flat segment and accounts for the complete table when setting its file and memory sizes.

PE executables and DLLs place imported integer tables in a separate read-only `.rdata` section. Five-section images use a shorter optional header to retain the 512-byte header alignment. Wine exercised both import layouts and the coexistence of code, initialized data, BSS and read-only tables.

ELF shared libraries map the same read-only tables before writable sections. ELF and COFF objects keep distinct read-only section records and relocation symbols. The mixed fixture verifies read-only, initialized and zero-fill regions together, including C-linked objects and dynamic string relocations.

The expression comparison covers 809 cases for native `%assign`, including negative division and remainder, wrapping comparison differences and shifts at the 64-bit boundary. The 800 cases accepted by the native path were byte-identical to NASM. The runtime and data fixture passed in all optimization modes on Arch and under Wine.

Imported assembly can place initialized integers in writable `.data` and reference them from `.text`. A C caller verified three successive updates through the native Windows DLL under Wine. Linux shared output matched the NASM path at runtime. Both host compilers emitted identical Windows DLLs and the native and NASM ELF and COFF objects each contain the expected initializer.

The `--asm` flag now keeps a NASM-format listing without selecting NASM to compile the artifact. The 234-case Arch audit produced byte-identical binaries with and without `--asm`. The Windows compiler under Wine verified the same behavior for executables, COFF, a DLL, a Linux shared library, and Unicode paths.

At this stage, all 234 Arch builds and all 261 Windows builds under Wine passed, including objects and shared libraries. The full Arch suite passed. Module assembly, packed double loops and the Windows assembly and foreign-call fixtures matched NASM at runtime and produced identical bytes when cross-compiled. In the 201-build Windows comparison, 192 retained identical output and nine moved to the built-in backend. Native Windows verification is pending.

| Portable optimized build on Arch | NASM → built-in compile time | Executable size before → after |
|---|---:|---:|
| Module assembly | 6.410 → 2.582 ms | 1,200 → 1,294 bytes |
| Packed double loops | 13.324 → 3.358 ms | 4,616 → 4,747 bytes |
| Windows inline assembly cross-build | 9.317 → 2.613 ms | 2,468 → 3,584 bytes |

Timings are medians of 31 interleaved runs. General NASM compatibility and native Windows verification remain outside the audit total.

Median optimized compile time over 31 interleaved Arch runs against `58377cf` was 3.359 → 0.687 ms for the numeric macro fixture, 3.508 → 0.804 ms for data directives, and 3.603 → 0.838 ms for local labels and jumps. The baseline uses NASM for these three fixtures.


### External branches in ELF objects

Imported `extern` declarations can supply branch targets in ELF `--object` output. The writer emits one undefined global symbol for each referenced name. It stores a zero 32-bit displacement and writes an ELF RELA entry against that field with addend `-4`. `wrt ..plt` selects `R_X86_64_PLT32`; a bare branch selects `R_X86_64_PC32`. The fixture covers BSS and read-only local symbols alongside undefined global symbols. It checks relocation types, addends and call and jump opcodes against NASM in all three modes. Arch linked both compilers' objects against a dynamic library and exercised conditional, tail and direct branches. Over 51 interleaved Arch runs, the portable optimized external branch fixture compiled in 0.931 ms, down from 3.393 ms through NASM, and the object size fell from 2,128 to 1,488 bytes. The existing mixed-static fixture took 1.064 ms versus 1.077 ms and retained identical object bytes. This support is for relocatable ELF output. The direct shared-object writer would need a PLT, GOT and dynamic import records to resolve the same imports. [x86-64 ABI](https://gitlab.com/x86-psABIs/x86-64-ABI/-/blob/master/x86-64-ABI/low-level-sys-info.tex)

### Named ELF sections

The front end visits named sections in source order so local labels retain the scope of their preceding global label. It then groups instructions by section. The encoder records the actual byte span of each section, sets its alignment independently, and emits section-relative relocations for cross-section branches, instruction operands and initialized pointers. The ELF writer keeps these section symbols before external and exported symbols. The fixture checks `.text.hot` reopening, `.text.cold`, writable and read-only custom sections, and references to ordinary BSS and read-only storage. Native and NASM objects match the custom bytes and attributes and link to shared libraries that return `42` then `11`. Both hosts produced identical ELF objects in all three modes. Over 61 interleaved Arch runs in `-O` mode, the named section fixture took 0.985 ms with the built-in encoder and 3.587 ms through NASM. Its output shrank from 2,800 to 2,272 bytes. The mixed-static object and hello executable kept identical bytes, with median compile times of 1.070 → 1.103 ms and 2.182 → 2.198 ms. [NASM ELF section attributes](https://www.nasm.us/doc/nasm09.html#section-9.10.2)

### Named COFF sections

Named code, initialized data and read-only sections use the shared object-section lowering. The COFF writer adds section symbols and emits section-relative `IMAGE_REL_AMD64_REL32` and `IMAGE_REL_AMD64_ADDR64` records. Section headers hold short names inline or use slash-prefixed decimal references into the COFF string table. The fixture checks reopens, custom permissions, long and short names, and a mix of standard and named sections. Cross-host COFF output is byte-identical in all three modes. LLVM-MinGW linked both assembler outputs into executables that returned the expected values under Wine. Over 61 interleaved Arch runs, the portable optimized cross-build dropped from 3.431 ms to 0.965 ms and the object from 1,474 to 919 bytes. The existing mixed-static COFF object remained identical, with median times of 1.054 → 1.075 ms. [Microsoft COFF section format](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#section-table-section-headers)

### x87 instruction coverage

The x87 encoder covers stack arithmetic, comparisons, conditional moves, environment and status operations, and integer, real and BCD memory formats. Address-size overrides and RIP-relative references use the shared addressing encoder. The 1,438-case comparison covers the control forms, explicit stack register orders and memory sizes. The runtime fixture stores and reloads an 80-bit value and returns `42` on Arch and under Wine. In the 201-build Windows comparison, 153 executables remained identical and 48 changed only the opcode byte of `fmul st0, st0` from `0xd8` to NASM’s `0xdc` encoding. Both encodings multiply the top of the x87 stack by itself. Runtime results matched in the comparison. [Intel x87 instruction reference](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)

### External branches in COFF objects

The COFF writer emits `IMAGE_REL_AMD64_REL32` against an undefined external symbol for direct calls and jumps to an imported `extern`. A symbol referenced only in a `times 0` statement is retained without a relocation, as in NASM. The fixture checks the call, conditional jump and tail jump inside a named code section alongside local symbols. LLVM-MinGW linked the built-in and NASM objects to a C program. Both passed under Wine in all optimization modes. [Microsoft COFF relocations](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#coff-relocations-object-only)

### Rasm artifact builds

`rzc` writes executables, objects and shared libraries through Rasm. Unsupported forms return a build error before output publication. `-S` writes the existing `.asm` listing for source inspection and independent NASM comparisons. Pure Razum project fingerprints use compiler identity, manifest and source inputs.

### Standalone encoder audit

The internal encoder suite runs `tests/encoder/test_parity.py` with `--require`. It builds each fixture in plain, portable `-O` and Zen 3 modes with NASM and the C linker unavailable. It reports executables, objects and shared libraries separately. A required external tool fails the test. The December 4 matrix passed 312 Arch cases and 339 Windows cases under Wine. Both sets include the external ELF branch fixture and named section fixtures targeting ELF and COFF. Native Windows CI verification is pending.

### Native Windows GUI subsystem

The PE writer uses the resolved program subsystem for executables and DLLs. A source declaration and the CLI overrides work in both the compact and variable import layouts. All modes preserved the header value and matched the NASM runtime results under Wine. Linux cross-builds produced identical PE bytes, and a C caller verified the DLL export.

The Arch suite passed. All 201 existing Windows corpus outputs retained identical bytes. The GUI checks extend beyond the existing audit, which still passes all 234 Arch and 261 Windows builds under Wine. A fresh Arch source build used an existing Razum seed with NASM unavailable, and the resulting compiler cross-built a GUI executable. Native Windows verification is pending.

## Current compiler benchmarks

Ryzen 7 5700X, Windows 11, November 24, 2026. The baseline is `da45598` and the candidate prioritizes loop-heavy values when integer registers fill. Times are elapsed milliseconds, with seven interleaved runs after a warm-up. Each executable produced identical output for its workload. GCC and G++ 16.2 use `-O3 -march=znver3 -fwrapv -ffp-contract=off`. Rust 1.99 uses `-C opt-level=3 -C target-cpu=znver3`.

| Workload | Before `-O` | After `-O` | Before Zen 3 | After Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|---:|
| Mandelbrot | 116.52 | 115.98 | 57.29 | 57.52 | 207.01 | 206.61 | 207.33 |
| Integer loop | 98.62 | 99.15 | 50.63 | 50.55 | 90.66 | 90.51 | 59.17 |
| Quicksort | 337.81 | 337.79 | 338.00 | 338.08 | 394.95 | 396.91 | 307.09 |
| Collatz | 329.45 | 329.81 | 330.11 | 331.33 | 341.69 | 339.52 | 294.26 |
| Fibonacci (runtime input 38) | 3.10 | 3.12 | 3.00 | 3.25 | 45.45 | 45.47 | 81.71 |
| Sieve | 204.61 | 204.67 | 203.92 | 204.66 | 183.91 | 184.81 | 202.41 |

The six Razum benchmark binaries matched the baseline byte for byte for each target on Windows and WSL. Their timing differences reflect run-to-run variation. The register-pressure probe exercises the allocator when more eligible values are present than there are registers.

The wider Windows comparison covered 69 programs from the tests, examples and standard compiler benchmarks. All 69 plain binaries matched byte for byte. For each optimized target, 44 matched and 25 changed.

### Register allocation under pressure

The allocator keeps declaration order until all seven non-volatile integer registers are in use. It weights loop references by 1, 4, 16 and 64 per nesting level. Bases and indices that can form a scaled x86 address get four times that weight. A replacement needs more than three times the incumbent's score. The allocator also keeps the single wide parameter eligible for tail-recursion lowering. The pressure probe runs 100 million iterations with eight parameters and a side-effecting helper. Run `rzc tests/programs/register_pressure.rz -O -o register-pressure`, then pass `100000000` to the executable. The second row group uses the explicitly cached keys from the [Quicksort experiment](#quicksort-load-reuse-experiment). Times are milliseconds, with 11 interleaved timed runs after a warm-up and matching output.

| Probe | Target | Windows before → after | WSL before → after |
|---|---|---:|---:|
| Register pressure | `-O` | 422.10 → 122.72 | 399.33 → 109.89 |
| Register pressure | `-march=znver3` | 422.22 → 122.79 | 396.83 → 109.97 |
| Quicksort with explicit keys | `-O` | 312.63 → 312.33 | 329.74 → 334.90 |
| Quicksort with explicit keys | `-march=znver3` | 313.04 → 311.25 | 329.62 → 332.32 |

The loop's two accumulators and induction variable move from stack slots into registers in the pressure probe. The explicitly cached Quicksort keys also fit in registers, but this follow-up timing showed no clear speedup. The Linux environment probe retains its original scaled addressing and matches the baseline byte for byte.

In the separate allocator-only library run against `da45598`, 900 bundled integer sorts took 35.602 → 26.269 ms on Windows and 33.264 → 25.271 ms on WSL. All 18 cross-platform library workloads were rerun.

WSL process-startup times varied across library runs. A focused 31-pair repeat of the process probe measured a median paired difference of +0.75%. Individual measurements ranged from 42 to 94 ms on both builds.

### WSL compiler measurements

Fedora under WSL 2 on the same host. Seven interleaved timed runs after warm-up. GCC 16.2.1 uses the same C flags as on Windows. The table reports elapsed milliseconds.

| Workload | Portable `-O` before → after | Zen 3 before → after | C |
|---|---:|---:|---:|
| Mandelbrot | 115.56 → 115.44 | 56.54 → 56.28 | 206.39 |
| Integer loop | 97.33 → 97.48 | 49.52 → 49.56 | 89.44 |
| Quicksort | 332.29 → 332.68 | 333.08 → 334.85 | 411.56 |
| Collatz | 328.89 → 329.42 | 329.41 → 328.85 | 341.05 |
| Fibonacci (runtime input 38) | 0.60 → 0.56 | 0.59 → 0.66 | 40.92 |
| Sieve | 242.26 → 246.94 | 237.85 → 251.33 | 228.07 |

## Masked double loops

Mandelbrot on Windows 11 and a Ryzen 7 5700X on November 23, 2026. Each entry is the median elapsed process time of nine interleaved rounds after one warm-up. All executables printed `439736`. The baseline compiler is `39b57bb`. GCC and G++ 16.2 use `-O3 -march=znver3 -fwrapv -ffp-contract=off`. Rust 1.99 uses `-C opt-level=3 -C target-cpu=znver3`.

| Build | Median elapsed time | Executable bytes |
|---|---:|---:|
| Previous portable `-O` | 243.82 ms | 1,992 |
| Portable `-O` with SSE2 | 119.03 ms | 2,608 |
| Previous `-march=znver3` | 244.40 ms | 1,976 |
| `-march=znver3` with AVX2 | 59.51 ms | 2,488 |
| C | 211.07 ms | 38,747 |
| C++ | 215.64 ms | 38,747 |
| Rust | 212.46 ms | 1,230,291 |

The optimizer accepts a specific shape of independent nested double loops. The counted total cannot feed a lane's calculations, and the bounds and step limit must remain invariant. The packed inner loop has enough registers for up to 15 values including comparison scratch, with one more register for the active-lane mask. A candidate that cannot fit or that needs an unsupported operation follows the scalar path. Division is available in initializers, where every lane runs. A division in the guard or update forces the scalar path because inactive lanes would otherwise divide zero by zero. Enabled floating-point traps also take the scalar path. The SSE2 path resumes the scalar loop from the current group on an unordered comparison so a quiet NaN does not set the invalid flag. See [optimizer behavior](docs/optimizer.md).

Both variants agree with the scalar count and floating-point sticky flags across 480 differential cases and all four rounding modes. Of 61 comparable Windows binaries, all matched byte for byte without optimization. With `-O` and with `-march=znver3`, only Mandelbrot changed. In the Quicksort assembly the two partition scan comparisons read their keys from memory, then the swap loads the same keys again.

### Quicksort load-reuse experiment

Ryzen 7 5700X on November 24, 2026. First, a hand-edited assembly prototype loaded each key into a scratch register for the scan comparison and reused it in the swap. Over 21 alternating timed runs on Windows, portable `-O` took **343.17 → 335.29 ms** and `-march=znver3` took **345.43 → 334.62 ms**.

A separate source prototype initialized each key before its scan loop, refreshed it after moving the index, and wrote the two saved values during the swap. The standard benchmark sorted 5 million `long` values and checked the output checksum. The bundled sort probe exercised the same rewrite on 2,000 arrays of 2,048 values each, timing the sorts and checking every resulting order and the checksum. Times are milliseconds over 11 alternating measured runs after a warm-up.

| Workload | Target | Windows before → after | WSL before → after |
|---|---|---:|---:|
| Quicksort benchmark | `-O` | 341.92 → 313.41 | 333.54 → 331.59 |
| Quicksort benchmark | `-march=znver3` | 340.26 → 313.44 | 334.36 → 331.76 |
| Bundled Quicksort probe | `-O` | 134.50 → 137.58 | 136.69 → 137.38 |
| Bundled Quicksort probe | `-march=znver3` | 132.63 → 136.31 | 137.89 → 137.30 |

The allocator used for this experiment put the right key on the stack because seven register values were already live. The benchmark gain varied by host and the bundled sort showed no consistent gain. See the [later register-allocation measurements](#register-allocation-under-pressure).

## Inlining and loop invariants

Windows 11 on the Ryzen 7 5700X, November 23, 2026. Median process milliseconds from seven interleaved runs after one warm-up. Each row checks identical output across its executables. The baseline compiler is from `7e905e7`. GCC and G++ 16.2 use `-O3 -march=znver3 -fwrapv -ffp-contract=off`. Rust 1.99 uses `-C opt-level=3 -C target-cpu=znver3`. Peer columns are from the Zen 3 run.

| Workload | Before `-O` | After `-O` | Before Zen 3 | After Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|---:|
| Library `min` in the loop | 332.54 | 133.64 | 330.90 | 132.67 | | | |
| Invariant signed division | 155.09 | 24.92 | 155.29 | 25.10 | | | |
| Quicksort | 338.87 | 339.09 | 341.24 | 340.80 | 400.52 | 406.46 | 311.80 |
| Mandelbrot | 238.91 | 243.01 | 239.93 | 242.27 | 207.82 | 208.98 | 210.97 |
| Integer loop | 99.68 | 99.10 | 51.46 | 51.38 | 91.72 | 91.31 | 59.95 |

The helper probe imports `math.integer` and sums `min(state, cap)` over 100 million iterations with `cap = 38000` and `state = (state * 1664525 + 1013904223) & 65535`, starting from `state = 1`. The division probe sums `quotient ^ i` for `i` from zero through 99,999,999. Each iteration declares `long quotient = numerator / denominator;` with runtime inputs `987654321` and `173`. The helper executable stays at 1,552 bytes. The division probe grows from 2,064 to 2,072 bytes.

All six standard benchmark binaries match the previous compiler byte for byte with the same optimized target flags. Their timing differences show run-to-run variation. All 60 comparable Windows outputs without optimization also match byte for byte. With either optimized target, 35 of those 60 outputs match and 25 contain changed code. Mandelbrot is next for independent floating-point SIMD lanes because it has a larger measured Zen 3 gap than Quicksort. See [optimizer behavior](docs/optimizer.md).

## Loop optimization

Windows 11 on the Ryzen 7 5700X, November 23, 2026. Median process milliseconds over seven rounds after one warm-up, with interleaved execution and identical output checks. Each before/after pair uses the same target flags. The baseline is `c723e9a`. G++ 16.2 uses `-O3 -march=znver3 -fwrapv -ffp-contract=off`. Rust 1.99 uses `-C opt-level=3 -C target-cpu=znver3`.

| Workload | Before `-O` | After `-O` | Before Zen 3 | After Zen 3 | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|
| Integer loop | 175.30 | 98.46 | 175.50 | 50.96 | 90.44 | 58.61 |
| Mandelbrot | 325.23 | 238.16 | 282.73 | 237.89 | 207.74 | 206.40 |

SSE2 processes two 64-bit or four 32-bit elements per group. AVX2 doubles those widths. The wide induction square uses a packed 32-by-32-to-64 multiply when its range fits, or includes the high-word contribution when the range is unknown. Floating-product reuse keeps the test and body calculations at the same precision and preserves the short-circuit test order. See [optimizer behavior and benchmark commands](docs/optimizer.md).

## Compiler optimization on Zen 3

Windows 11 on Ryzen 7 5700X, November 23, 2026. Median elapsed milliseconds over five runs after one warm-up, including process startup. Benchmarks require identical output. The old compiler is `625d8f5` with `-O`. The C and C++ columns use GCC/G++ 16.2 with `-O3 -march=znver3 -fwrapv -ffp-contract=off`. Rust 1.99 uses `-C opt-level=3 -C target-cpu=znver3`. Those peer timings are from the run with portable `-O`. The separate `-march=znver3` run changed only the Razum target flags.

| Workload | Old `-O` | New `-O` | New Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|
| Collatz | 516.86 | 329.18 | 330.37 | 339.50 | 339.67 | 293.93 |
| Fibonacci (runtime input 38) | 146.94 | 3.07 | 3.23 | 45.94 | 46.52 | 81.51 |
| Integer loop | 204.74 | 175.58 | 175.25 | 90.90 | 91.25 | 58.73 |
| Mandelbrot | 480.25 | 325.49 | 283.00 | 206.66 | 206.57 | 206.79 |
| Quicksort | 339.92 | 337.66 | 340.80 | 396.94 | 395.63 | 306.79 |
| Sieve | 222.54 | 206.37 | 216.36 | 184.77 | 188.85 | 203.64 |

Goose `a5ab89f`, built locally with its GCC backend, took 4.22 ms for Fibonacci in the same run. Razum's pure-recursion table removes many small recursive calls. At that runtime the process launch is a substantial part of the measurement. Quicksort took 300.77 ms with GCC `-O2` and 301.63 ms with G++ `-O2`, ahead of Razum. The integer loop and Mandelbrot have the largest gaps against the other compilers. See [optimizer behavior and commands](docs/optimizer.md).

A WSL loopback sanity check with two server workers, 64 connections, and 16 pipelined requests per write measured 1.23–1.45 million req/s before and 1.34–1.62 million req/s after, with zero failures. Two runs per compiler give overlapping ranges.

## Audit follow-up measurements

Compared against `5af3f11` on November 23, 2026. In Fedora under WSL, a loopback static `HEAD` for a 32 MiB file went from 4.73 ms to 0.21 ms (median of eight after warm-up). The server's resident memory increase went from 32 MiB to zero. A 64 MiB same-filesystem copy took 33.8 ms before and 31.4 ms with staging and the kernel copy fast path (median of seven). Cross-filesystem copies can use the existing buffered loop when the kernel fast path is unavailable.

On Windows, the HTTP example fell from 39.1 ms to 21.8 ms for `--check` and from 284.5 ms to 270.2 ms for a full build. The hello-world full build took 16.8 ms before and 17.3 ms after. These are wall-clock medians of 17 interleaved runs. Comparing executable outputs with and without `-O` gave 106 byte-for-byte matches and six changes from the static HTTP handler and its test.

## Measured

Measured 2026-11-21.

| What | Value | How |
|---|---|---|
| `build/rzc.exe`, GCC 16.2 Release | 168,216 bytes | `stat -c %s`; includes the embedded libraries |
| `build/msvc/rzc.exe`, MSVC 14.51 Release | 88,576 bytes | `stat -c %s` |
| `int main() { return 0; }` | 372 bytes | `stat -c %s` |
| `examples/hello.exe` | 576 bytes | `stat -c %s` |
| `examples/tour.exe` (prints doubles) | 1,880 bytes | `stat -c %s`; double printing adds about 900 bytes of library code |
| `tests/programs/all_types.exe` | 3,048 bytes | `stat -c %s` |
| `examples/tour.asm` | 606 lines | `wc -l` |
| Compiler sources | 89 `.c` files, 20 headers | `find src` |
| `razum-setup.exe` | 2,280,070 bytes (GCC), 2,143,232 bytes (MSVC); `nasm.exe` is about 1.9 MB of it | `stat -c %s`, `ls` |
| `http` on 2 logical cores (affinity mask 3, one physical core with SMT), `GET /` → 13-byte body, load generator on the other 14 | 1,566,000 req/s with 16 pipelined requests per write (64 connections); 161,000 req/s one request per round trip (64 connections); 91,000 req/s over 1,000 connections; 0 failures; server working set 5 MB | Go load generator in the session scratchpad (`-c`, `-p`, 5 s runs), 2026-11-22 |
| Learning website, one Run | compile 16–31 ms, run 16 ms for a small program, through `/api/run` | the server's own `milliseconds` fields, 2026-11-22 |
| `http` HTTPS on 2 logical cores, ECDSA P-256 test certificate, TLS 1.3 | 117,000 req/s on keep-alive connections (64); 1,072,000 req/s with 16 pipelined; 2,470 new handshakes/s (64 clients, new connection per request; part of each handshake runs in LSASS, which is not limited to the 2 cores); server working set 9 MB | Go load tool with `-tls` and `-new`, 2026-11-22 |
| `http` idle connections | 64,401 held (then the load tool's own connects failed); server private memory 1.2 → 36.9 MB = 0.57 KB per connection; system nonpaged pool +627 MB for both ends on one machine ≈ 4.9 KB per socket; 2.2 CPU seconds in total while holding them | same tool, `-mode idle -sources 8`, PowerShell counters, 2026-11-22 |
| `threads` primitives, 16 logical cores | buffered channel 45 ns per value (1 sender, 1 receiver, capacity 1024); unbuffered round trip 650–700 ns; uncontended mutex lock + unlock 7 ns; uncontended `atomic_add` 1.7 ns; thread start + join 90 µs | `build/m/thread_bench.rz`, `QueryPerformanceCounter`, two runs, 2026-11-22 |
| `crypt` throughput, Ryzen 7 5700X, 16 MiB random input | MD5 690 MB/s, SHA-1 857, SHA-256 2,270, SHA-384 730, SHA-512 730, HMAC-SHA256 2,300; AES-256-GCM encrypt 3,000–3,400, CBC 1,200–1,270, CTR 315–327 (key stream and xor in razum); `secure_bytes` 5,200. Pure razum: base64 encode 445 / decode 137 (of text), hex 315 / 170, base32 290 / 245, base85 143 / 77, CRC-32 418, Adler-32 1,130, `xor_bytes` 550 | `crypt_bench.rz` (scratch, not in the repo) with `QueryPerformanceCounter`, two runs, 2026-11-22 |
| `crypt` per-call cost | `hash()` of 64 bytes 205–224 ns, raw `BCryptHash` 194–204 ns; so `hash` keeps its single start/update/finish path instead of a `BCryptHash` shortcut | the same run |
| `examples/worker_pool.rz` | 148,933 primes below 2,000,000 on 16 threads in 0.059 s | `time` |
| `gui_demo.exe` after the library constants became `const` | 45,084 bytes (was 45,756) | `stat -c %s`, 2026-11-22 |
| `gui` frame of `examples/gui_demo.rz`, 880×600 at 96 DPI, off-screen | 4.8 ms layout and drawing, 54 drawing commands | `build/m/gui_bench.rz`, 300 frames, `QueryPerformanceCounter`, 2026-11-21 |
| `gui_demo.exe` idle | 0 ms CPU over 3 s, 18.9 MB working set | PowerShell `TotalProcessorTime`, `WorkingSet64`, 2026-11-21 |
| `gui_demo.exe` | 45,756 bytes | `ls -la` |
| Test cases | 29 programs (28 + modules), 61 errors, a parallel print check, 11 HTTPS checks with curl, 2 multi-error files, 11 editor lookups, a Unicode console self-test, 7 code shapes, 306 module checks, a razum DLL used from razum and C, a mixed C/C++/razum CMake project, installer path-list unit test | `bash tests/run_all.sh` |
| Printing 200,000 lines to a file (`write_string` + `print` per line) | 0.97 s unbuffered, 0.017 s buffered (57× faster); identical output | `build/m/bench.rz`, best of 3 with PowerShell `Measure-Command`, 2026-11-21 |
| Cost of buffered output | +388 bytes per program that prints | 728 → 1,116 bytes for the benchmark |
| Loop speed vs C (benchmark by another tool) | faster than `gcc -O0`, slower than `gcc -O2` | `C:\Users\idom\Desktop\test` |


### Benchmarks against C (`python benchmarks/run.py`)

Best of 3 runs, Ryzen 7 5700X, gcc 16.2 `-O2`, 2026-11-22, rzc without optimization (every local in a stack slot). Output identical in every case.

| Benchmark | What it stresses | razum ms | gcc -O2 ms | razum / C |
|---|---|---|---|---|
| `fib` | recursive calls, `fib(38)` | 172 | 54 | 3.19 |
| `loop` | an integer loop, 400M steps | 444 | 168 | 2.64 |
| `mandel` | `double` arithmetic, 1200² points | 788 | 207 | 3.81 |
| `collatz` | branches and shifts | 683 | 315 | 2.17 |
| `sieve` | byte array, 50M | 337 | 202 | 1.67 |
| `quicksort` | array loads and stores, 5M `long` | 444 | 301 | 1.47 |

Program sizes: razum 1.6–2.4 KB, gcc 38–40 KB.

With `rzc -O` (variables in registers): `loop` 206 ms (1.22x), `quicksort` 342 (1.14x), `sieve` 215 (1.18x), `collatz` 518 (1.65x), `mandel` 480 (2.31x), `fib` 172 (3.26x). Details in [docs/optimizer.md](docs/optimizer.md).
### Sorting

`array_sort_items_long` (`rzc -O`) against `std::sort` and `qsort` (g++ 16.2 `-O2`), random 64-bit `long` keys (every byte differs, so radix sort makes all 8 passes), best of many rounds, 2026-11-22:

| Elements | razum | `std::sort` | `qsort` |
|---|---|---|---|
| 1,000 | 0.028 ms | 0.022 ms | 0.057 ms |
| 100,000 | 3.32 ms | 3.76 ms | 9.35 ms |
| 5,000,000 | 189 ms | 248 ms | 614 ms |

Where razum's radix sort overtakes its own introsort, 64-bit keys: 4,000 elements (0.128 against 0.138 ms); at 2,000 introsort still wins (0.063 against 0.067 ms). Hence the threshold `48 × bits`. Below about 3,000 elements razum is 1.2–1.3x `std::sort`, which is code generation, not the algorithm.

### JSON parser

A local Windows x86-64 run with `rzc -O` repeatedly parsed arrays of 4,096 objects with a name, integer ID, and boolean field. Median of three runs, measured around parsing only. The caller reused the same token buffer.

| Input per parse | Scalar prototype | Current parser |
|---|---:|---:|
| 167,937 bytes, five-byte ASCII names | 407 MB/s | 392 MB/s |
| 1,163,265 bytes, 248-byte ASCII names | 675 MB/s | 2,422 MB/s |

The SSE2 path helps long ASCII strings. Short records are dominated by token handling, and this sample was about 4% slower than the scalar prototype.

### Linux (Fedora 45 under WSL 2, same machine)

`python3 benchmarks/run.py`, best of 3, 2026-11-22. Without `-O`: `loop` 442 ms (2.64x gcc), `mandel` 796 (3.84x), `fib` 145 (3.32x), `collatz` 666 (2.06x), `sieve` 343 (1.70x), `quicksort` 454 (1.44x). With `-O`: `loop` 222 (1.32x), `quicksort` 356 (1.13x), `sieve` 227 (1.15x), `collatz` 548 (1.68x), `mandel` 482 (2.35x), `fib` 158 (3.59x). Sizes: razum 0.9–2.0 KB, gcc 12.6 KB. Hello world: 728 bytes.

### http on Linux

`benchmarks/http_load.c` (epoll load generator, `gcc -O2 -o http_load benchmarks/http_load.c -lpthread`, then `./http_load PORT CONNECTIONS PIPELINE SECONDS THREADS`). Server `rzc -O`, 2 workers pinned with `taskset -c 0,1`, load on `taskset -c 2-15`, `GET /` with a 13-byte body, Fedora 45 in WSL 2, 2026-11-22: 1,109,000 req/s with 16 pipelined requests (64 connections), 102,000 req/s one request per round trip (64 connections), 82,000 req/s over 1,000 connections, 0 failures, 364 KB resident. The Windows numbers above came from a different (Go) load tool, so compare trends, not exact values.

## Building

- GCC (MSYS2 UCRT64, from Git Bash): `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` then `cmake --build build`. Builds with `-Wall -Wextra -Wpedantic -Werror` and no warnings.
- MSVC: in a shell set up by `"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"`, `cmake -S . -B build/msvc -G Ninja -DCMAKE_C_COMPILER=cl -DCMAKE_BUILD_TYPE=Release` then `cmake --build build/msvc`. Builds with `/W4 /WX` and no warnings. Verified 2026-11-21 by compiling `tests/programs/all_types.rz` and `tests/modules/app.rz` with the result and comparing their output.
- MSVC has no variable-length arrays; use `arena_alloc` for arrays whose size is only known at run time.
- MSVC reports code after a `noreturn` call (`compile_error`) as unreachable (C4702) and fails the build; GCC does not. Write error checks as guards: `if (bad) compile_error(...); return value;`.
- CMake globs `libraries/**/*.rz` and `*.asm` with `CONFIGURE_DEPENDS`, so a new library file is embedded by the next `cmake --build build` without re-running configure.
- The installer: `cmake --build build --target razum-setup` (also `build/msvc`). The version is in two places: `project(razum VERSION ...)` in `CMakeLists.txt` and `version` in `editors/vscode/package.json`.
- `OBJECT_DEPENDS` does not expand generator expressions (`$<TARGET_FILE:rzc>` became a literal missing file); `setup.rc` depends on the `.vsix`, which depends on `rzc`.
- MinGW does not declare `ExitProcess` as `noreturn`; a `noreturn` function must end in `exit()`.
- Build both `rzc` and `rz` before packaging the VS Code extension. The installer target builds both tools automatically. The extension caches resolved import paths per manifest and retries a missing cache for visible files, so a build can clear diagnostics even when the lockfile bytes stay the same.

## Gotchas

- In WSL, `code` is the Windows VS Code (its path starts with `/mnt/`), so `razum-setup.sh` does not install the Linux extension there; install it from Windows or inside a Remote-WSL window.
- The VS Code extension finds its bundled compiler as `bin/rzc.exe` on Windows and `bin/rzc` elsewhere (`compilerPath` in `extension.js`).
- `crypt` P-256 scalar multiplication branches on key bits (double and add). A constant-time ladder is a separate follow-up.
- Linux `crypt` key expansion and scalar AES still do key-dependent table lookups. The scalar GHASH uses a bit-by-bit loop. Run the existing known-answer tests and `tests/programs/gcm_hardware_linux.rz` when changing [the accelerated or scalar paths](#linux-aes-gcm-phase-timings).
- The Linux SIGINT handler (`libraries/http/server/assembly/linux/signal.asm`) calls `http_console_stop` through the global function value `http_interrupt_handler`: a function or global used only from assembly is not marked as used and would be left out of the program.
- razum cannot dereference a cast directly (`*(uint *)&bytes[0]` is a parse error). Write `uint *at = (uint *)&bytes[0];` then `*at`.
- Linux `http`: an epoll event whose data is below 8 is a listener index; anything else is a `HttpConnection *`. The `epoll_event` structure is 12 bytes and packed on x86-64, so events are read from a byte array.
- After moving or adding library files, reconfigure CMake (`cmake -S . -B build`) if the embedded copy looks stale; the library glob is re-evaluated at configure time.
- `print_line` and `print_error` used to write `\r\n` on Linux too (the test runner strips `\r`, so the suites did not notice); they now have a `linux/` version. Search for a literal backslash-r with `grep -rnF '\r' libraries` (plain `grep '\r'` matches the letter r).
- A Linux program stores its environment pointer only if it links `rz@environment` (`libraries/program/assembly/linux/environment.asm`, used by `process`); `emit_linux_entry_point` adds the three instructions then.
- `process` ignores `SIGPIPE` on Linux before writing a child's input, so a child that exits early cannot kill the parent.
- On Linux, `threads` keeps the Windows lock function names on purpose: the shared channel code then compiles to the same direct kernel32 calls on Windows as before. Futexes work on 32-bit words, so the Linux lock and condition use the low half of the `long` fields. A new thread starts after the `syscall` instruction of `rz@thread_clone` on its own stack; the kernel writes its id into `ThreadControl.id` and clears it at exit (`CLONE_PARENT_SETTID | CLONE_CHILD_CLEARTID`), which is what `thread_join` waits for, so that memory must stay valid until then (hence a detached thread's control block and stack are freed later by `thread_reap`, called from `thread_start`, once the id is 0).
- WSL's minimal Fedora had no `awk`; `tests/test_parallel_print.sh` needs it (`sudo dnf install gawk`).
- `import windows;` and `import linux;` skip every folder search and load the built-in library: otherwise a library's own `windows/` platform folder would be loaded in its place (it happened in `filesystem`). A module checked on its own inside a `windows/` or `linux/` folder also loads its parent folder.
- Linux library code calls the kernel through `system_call` from `libraries/linux/`. Arguments are `long`; pass text as `(long)path` and buffers as `(long)&buffer[0]`. A negative result is `-errno`; `EINTR` (`-4`) means try again.
- Signed 64-bit division checks for a divisor of -1 first (`emit_divide`), because `idiv` faults on `LONG_MIN / -1`; the result wraps to `LONG_MIN` with remainder 0, as constant folding does. 32-bit division runs in 64 bits and needs no check.
- Constant folding keeps `float` arithmetic in double precision and rounds only when the value is stored or cast, like the generated code; `&&` and `||` fold their right side only when the left side does not decide (`fold_constant.c`).
- A normal build writes its assembly to `<output>.rzc-<process id>.asm` and deletes it after NASM succeeds, so an existing `name.asm` next to the source is never touched. If NASM fails, that file stays for the bug report. `--asm` and `-S` write `name.asm` on purpose.
- On Linux, `run_process` learns that `execv` failed through a close-on-exec pipe, so a program's own exit code 127 is passed on unchanged (`tests/test_cli.sh`).
- `printf(value)` shares `print`'s type dispatch. Its text path writes each call under the same stdout lock and routes `%n` through the platform newline routine. Use `write_string` for literal percent sequences.

- JSON tokens borrow the source bytes. `JsonToken.next` skips the whole subtree, and failed parses leave partial tokens that callers should discard.
- JSON string scanning uses SSE2 only after a short scalar prefix and reads only complete 16-byte chunks within the caller’s declared length.
- Use `time_monotonic_ns` for elapsed intervals and `time_unix_us` for UTC timestamps. The latter follows system clock adjustments.

- WSL can build this checkout in place, but give it its own build folder: `RZ_BUILD=$HOME/razum-build ./build.sh --test`. Sharing `build/` with Windows mixes two CMake caches. From Git Bash, call WSL as `MSYS_NO_PATHCONV=1 wsl.exe -e bash /mnt/c/...script.sh`, or Git Bash rewrites the `/mnt/...` path.
- Python's `Path.read_text` turns a lone carriage return into a newline. Two test scripts once held a raw CR inside `tr -d '...'` and broke that way; they now write `'\r'`. Edit files that may contain raw control characters as bytes.
- A library file below a folder named `windows` or `linux` exists only for that system (`fits_target` in `driver/load_program.c`). Do not name a folder in `libraries/` like that unless it is meant to be system-specific.
- Linux line ends are `\n` only: `rz@newline` is one byte there and two (`\r\n`) on Windows. Code that writes a line end itself must call `rz@write_newline`, not write `13, 10`.
- Files in `libraries/array/each/` and `libraries/array/integers/` are templates: `rzc` instantiates them (`driver/instantiate_template.c`), so `T` there is not a type of its own. Every name ending in `_T` gets the type appended, and `T` inside a string literal is left alone. The main file, files from `import`, and the siblings of a module checked on its own all go through `parse_source` in `load_program.c`, which is where instantiation happens.
- The output lock is left out (`rz@lock_output` is a bare `ret`) when `analysis/runs_on_one_thread.c` finds no way for a second thread to run razum code. A new way to start threads that does not pass a razum function as a value (for example a new kind of entry point) must be added there, or `print` loses its thread safety.
- In `codegen/`, an operand that is already in `rcx` was once detected by its text starting with `r`. With `-O` operands can be `rbx` or `r12`, so such checks must compare with `"rcx"` exactly (`emit_int.c`). A floating-point operand can be an `xmm` register, so a path that moves it through `rax` needs `movsd` instead (`emit_call.c`, stack arguments).
- After changing the extension's `version` in `editors/vscode/package.json`, CMake must reconfigure to pick up the new `.vsix` name; `installer/CMakeLists.txt` marks `package.json` as a configure dependency for this. Before that fix, a version bump left `razum-setup.exe` holding the previous `rzc`.
- A project folder or file named like a built-in library (`math/`, `text.rz`) hides that library for every file in the project, because the main file's folder and `-I` folders are searched before the built-in libraries. `import math;` then loads your `math/`, not razum's.
- A `program gui;` program has no console: `print` output is lost unless it is redirected, and `rzc --run` cannot show it. Build with `--console` while debugging.
- Windows refuses to load razum's one-section, 4-byte-aligned image when the section's size in memory is larger than its size in the file ("Exec format error" from bash). So there is no zero-filled memory past the end of the file; the output buffer comes from `VirtualAlloc` at the first write.
- File Explorer takes a file's icon from the user's "always open with" choice (`HKCU\...\Explorer\FileExts\.rz\UserChoice`, here `Applications\Code.exe`, which showed VS Code's generic icon), not from the extension's default ProgID. The installer deletes `UserChoice` and `UserChoiceLatest`; if Windows refuses, it tells the user how to choose again.
- .NET Framework's `System.Drawing.Icon` cannot read PNG-compressed `.ico` frames ("Requested range extends past the end of the array"); Windows itself can. Check `rz.ico` by extracting its PNG frames instead.
- Library functions are checked after the program's own, so struct parameter types must be resolved with the signatures (`check_signatures`), not per function body; otherwise a library's `File` and the caller's `File` compare unequal.
- A module checked with `--check` loads only its own folder's `.rz` files; library files therefore `import` other parts of their library (`import text.characters;`), which also documents their dependencies. `tests/test_module_checks.sh` checks every library and module file this way.
- A library file must not `import` its own library (`import gui;` inside `libraries/gui/`): `rzc --check` loads the file from disk and the embedded copy of the same file, and reports every function twice. Import the sibling folders instead (`import gui.state;`).
- Tests that drive `gui` through `gui_window_procedure(0, ...)` must send one click per frame and call `gui_frame()` between builds: the mouse position is shared, and layout continues from the previous build otherwise.
- `PrintWindow(window, dc, 2)` (`PW_RENDERFULLCONTENT`) captures a `gui` window even when it is covered; the capture includes the invisible resize border.
- Python's `json.dumps` writes a `\b` it read from a normal string literal as a backspace escape; edit `razum.tmLanguage.json` with `chr(92)` or by hand.
- A type name in a declaration is parsed before enums are known, so enum names first become struct-name shapes and `resolve_shape` turns them into `int` shapes with `enumeration` set; every cached `type` (globals, parameters, return types, declarations, casts) is re-read from the shape after resolving.
- `(Name)` is read as a cast when the next token starts a value (a name, number, character, string, keyword, `(`, `!`, `~`), so `(Color)(x + 1)` works; `(f)(x)` therefore needs `f(x)`.
- `GetQueuedCompletionStatusEx` can hand one worker several stop packets in one batch; a worker that returned at the first lost the others and the next worker waited forever. Workers now finish the batch, re-post the extra stop packets and then return.
- Literal lengths passed to `http_out` are counted by hand: `"\r\nServer: razum\r\nDate: "` is 23 bytes, not 25. The two extra bytes put a `\0` into the `Date` header, which curl rejects ("Nul byte in header"). `tests/programs/http_server.rz` now checks the exact `Date` layout instead of hiding that line.
- An SChannel server cannot use a `.pfx` key imported with `PKCS12_NO_PERSIST_KEY`: `AcquireCredentialsHandleW` returns `0x8009030E` (`SEC_E_NO_CREDENTIALS`), because the handshake runs in LSASS. `PKCS12_NAMED_NO_PERSIST_KEY` (0x20000) makes the import itself fail here. Importing with `CRYPT_USER_KEYSET | PKCS12_ALWAYS_CNG_KSP`, acquiring the credentials and then `NCryptDeleteKey` works: later handshakes still succeed and `%APPDATA%\Microsoft\Crypto\Keys` is unchanged (`tests/test_https.sh` checks both).
- curl's Schannel backend reports "remote party requests renegotiation" on every TLS 1.3 connection: that is the server's post-handshake session ticket, not an error.
- `process_run` stops a program that exceeds its output limit; if the program already ended on its own, its own exit code is reported instead of 1. Tests check only `truncated` and the output there (an earlier exact exit-code check failed 2 times in 24 parallel runs).
- The website's server entry is `learn.rz`, not `server.rz`: a file named `server.rz` next to a `server/` folder imports itself.
- `website/start.ps1` prefers `build\rzc.exe` over the installed `rzc`, because the installed one may predate libraries the server needs.
- `setjmp` must stand alone in an `if` condition (C17 7.13.1.1); `diagnostic_try` uses `if (setjmp(here) == 0)` and only reads locals that are not changed after it.
- Bash heredocs in this environment turn `\n` inside C string literals into real line breaks; write C files with the Write tool or Python.
- Winsock's exports are plain words (`send`, `recv`, `bind`, `listen`, `connect`, `shutdown`). Declared in `windows`, they broke `tests/programs/gui_offscreen.rz`, which has its own `send`; they live in the separate `winsock` library.
- Listening on anything but loopback makes Windows Firewall ask the user once per program; automated tests use `127.0.0.1` and `::1` only.
- A program file named like a library shadows it for its own imports: `tests/programs/threads.rz` with `import threads;` imported itself (local modules come first), which showed as "unknown type 'Mutex'". Test and example files must not share a library's name.
- The Docs tab fetches `/docs/language.md` and `/docs/libraries.md`. Register `/docs/` before the `/` public route because routes are tried in order. The viewer splits Markdown into topics at `##` headings outside code fences. Search can link to headings and first-column function signatures. A heading or signature rename can change its URL. `tests/test_website.sh` checks the reference against the library folder inventory and tests links and search.
- The learning server also starts from a binary built into `build/` when run from the repository root. A standalone copy needs `public/` beside it and uses a sibling `docs/` for the reference. Missing reference files leave the course and playground available. If `razum-learn.exe` is still running, Windows keeps the executable open and NASM cannot overwrite it. `website/start.ps1` checks for the running copy before compiling.
- `print` from several threads: each call is atomic (`rz@lock_output`), separate calls interleave. `tests/test_parallel_print.sh` checks 8 threads × 5,000 whole lines.
- A struct may point to its own kind (`Node *next`): pointer fields resolve the struct's name without laying it out, so the layout never recurses.
- `(x).field` and `(x)[i]` need postfix parsing after parentheses; `(*link).value` exposed that it was missing.
- NASM's `bin` format allows `&` on a label only after subtracting another label of the same section: relocation entries use `(pe@reloc@N - pe@dos) & 0xFFF`.
- A razum DLL was loaded at `0x7FFF54220000` instead of its preferred `0x180000000` (ASLR) and its string data still worked, so the relocations are exercised by `tests/test_dll.sh`.
- CNG algorithm pseudo-handles (`BCRYPT_SHA256_ALG_HANDLE` = `0x41`, `BCRYPT_HMAC_SHA256_ALG_HANDLE` = `0xb1`, `BCRYPT_AES_GCM_ALG_HANDLE` = `0x1e1`, ...; values from `bcrypt.h` in SDK 10.0.28000) work with `BCryptCreateHash`, `BCryptHash`, `BCryptDeriveKeyPBKDF2` and `BCryptGenerateSymmetricKey` on Windows 10+, with a null object buffer (CNG allocates it). They avoid `BCryptOpenAlgorithmProvider`, which takes UTF-16 names razum cannot write as literals.
- `BCryptEncrypt` and `BCryptDecrypt` update the IV buffer in CBC mode, so `aes_cbc_encrypt` copies the caller's IV first. `BCryptDecrypt` in GCM mode returns `STATUS_AUTH_TAG_MISMATCH` (`0xC000A002`) on a changed tag; `aes_gcm_decrypt` then zeroes `target` in case plaintext was written.
- Every CNG length is a 32-bit `ULONG`: `hash_update` and `secure_bytes` feed 1 GiB at a time, the ciphers return `-1` above 4 GiB.
- A `char` array cannot be cast to `byte *` ("an array cannot be converted to pointer"); it must go through `char *` first, which `as_bytes` does. Outputs in `crypt` are arrays, so a heap buffer from `new byte[n]` cannot be a target; use a global array for large data (a 16 MiB global worked in the benchmark).
- `crypt` naming: `secure_int` and `secure_bytes` instead of `random_*`, because `math.random` already owns `random_int` and both libraries may be imported together.
- `crypt` speed limits: AES-CTR runs at a tenth of GCM because the counter blocks and the xor are built byte by byte in razum; building them 8 bytes at a time or in an `asm` block is the upgrade when CTR is needed above about 300 MB/s. Base85 decoding was 23 MB/s with a linear alphabet search and 77 MB/s with range checks.
- MSVC links a razum DLL through `lib /def:x.def /machine:x64 /out:x.lib`; GCC (MinGW) links the `.dll` directly.
- The PE export directory includes mutable data alongside functions. The generated `.def` marks those exports `DATA`, and the header declares them with `dllimport`. `DllMain` accepts Windows load and thread notifications on x86-64. PE unwind metadata and native static TLS are separate compiler and loader work.
- CMake with MinGW names a shared library `libname.dll`; razum's `extern "name"` looks for `name.dll`, so C DLLs used from razum set `PREFIX ""`.
- An imported target's `INTERFACE_INCLUDE_DIRECTORIES` must exist at configure time; `add_razum_library` creates the output folder before the header exists.
- `&function` must not go through the address-of-a-place path: a function value is already an address (the first callbacks test crashed `rzc` there).
- `link_units` scans only the text it is given: references made by `rz@entry` (`rz@arguments`) are added to the scanned text separately.
- Buffered output is lost when a program ends without `rz@entry`'s flush: an `asm` block calling `ExitProcess` directly, or a crash.
- Windows PowerShell 5.1 adds a UTF-8 byte order mark when piping text into a program, and editors can save files with one; the lexer skips `EF BB BF` at the start of a source.
- `razum-setup.exe` is a GUI-subsystem program: it writes `--quiet` output to an inherited standard output or, failing that, to the parent console (`AttachConsole`), and shells only wait for it when its output is piped.
- `.gitignore` ignores `*.asm` (generated output) with exceptions for `libraries/**/*.asm` and `tests/**/*.asm`. A new folder of hand-written `.asm` elsewhere needs its own exception, or `git add -A` silently skips it.
- Windows PowerShell 5.1 (.NET Framework) `ZipFile.CreateFromDirectory` writes entry names with `\`; VS Code rejects such a `.vsix`. `package.ps1` writes each entry itself with `/`.
- `CreateProcessA` with a NULL application name does not resolve a relative path written with `/`. `run_process` passes the full path from `GetFullPathNameA` as the application name.
- A child process only writes into the parent's redirected stdout (a pipe or file) when handles are inherited: `run_process` sets `STARTF_USESTDHANDLES` and `bInheritHandles = TRUE`.
- NASM accepts `$` before any name to force it to be a label, and `@` inside names; that is the basis of the naming scheme in [docs/codegen.md](docs/codegen.md).
- NASM local labels (`.x`) belong to the last label without a dot. In a function that is `$name`, so locals, compiler labels and labels in `asm` blocks are per function. An `asm` label with a variable's name (`.count:` next to variable `count`) is a duplicate definition.
- Never put a raw CR byte in a test `.sh` file: Git Bash drops CR when reading scripts. Use `${text//$'\r'/}`. Generating such scripts through nested shell and Python quoting mangled the escapes several times; write them with an editor instead.
- Windows console output from the programs ends lines with CR LF; the test scripts strip CR before comparing.
- Text is UTF-8 everywhere. On a console, `rz@write_to` converts it to UTF-16 and calls `WriteConsoleW` (in chunks of at most 16 KiB that end on a character boundary); files and pipes get the exact bytes. It deliberately does not call `SetConsoleOutputCP(65001)`: the code page belongs to the console, so it would stay changed in the user's shell after the program ends, or after a crash. A character split exactly where the 64 KiB output buffer fills can still show as `�` on a console.
- Console input uses `ReadConsoleW` and converts each character to UTF-8 (only whole characters are kept when the array is full); `ReadFile` on a console returns the OEM code page, which garbled every non-ASCII letter.
- `tests/test_unicode.sh` gets a console of its own (`FreeConsole`, `AllocConsole`, hidden at once), prints, reads the screen back with `ReadConsoleOutputCharacterW` and types into it with `WriteConsoleInputW`, because a pipe never takes the console path. A window may flash for a moment. The same check with plain `WriteFile` fails, so the test does catch the old behaviour.
- The `text` library must not import `windows`: `import text;` would then bring every Windows declaration into the program, and programs with their own `extern GetSystemMetrics` failed. `to_utf16` and `from_utf16` are therefore plain razum, not `MultiByteToWideChar`.
- `--stdin` errors name the path given on the command line, with `/` separators. The editor extension compares paths after `path.resolve`, case-insensitively.

- Linux GUI uses a local Wayland socket or X11 display. WSLg provides both on the same Windows desktop. Unset `DISPLAY` to verify native Wayland and unset `WAYLAND_DISPLAY` to exercise the X11 client. The smoke test asserts the backend actually selected.
- Wayland buffers stay busy until the compositor releases them. The Linux GUI draws into its own pixel buffer and copies into one of two available `wl_shm` buffers. Resizing allocates fresh buffers, so the compositor can finish reading old content safely.
- The embed script sorts GUI Windows files by their former paths so moving them into platform folders keeps the same Windows function order and executable bytes.

- A five-second idle test of the 1920 × 1080 ACK canvas on Hyprland recorded zero process CPU ticks and 16,740 KiB resident memory. The older continuously animated 1440 × 860 preview recorded approximately 12.3% of one core and 15,068 KiB resident memory in a three-second idle sample. The canvas draws directly into Wayland shared buffers.
- A 450 ms screen-canvas trace on the 280 Hz output recorded 126 presentations, one reused callback ID and no overlapping outstanding frame requests. A separate live check clicked a visible annotation stroke and the lower Wayland window received the click.
- On Hyprland, 24,480 pixels from an ACK panel’s border, labels and controls matched before, during and after a drag. The main panel moved across 1,178 horizontal and 238 vertical pixels while the dock stayed centered.

- The 400-frame Arch offscreen GUI benchmark had a 10.888 ms baseline and a 15.141 ms median with antialiased software shapes over 21 measured runs. The measured difference was approximately 11 µs per frame. This probe measures drawing rather than compositor presentation.

## Learn curriculum checks

The browser and `website/check_lessons.py` read the same lesson file. Repeated `--- hint` sections are shown in order. The server test runs the starters and solutions and checks exit status as well as output. Preserve lesson IDs when revising the course because saved code and completion use those IDs.

All 32 lessons passed against the Arch server and the Windows server under Wine. A headless browser checked hint order, the mobile Decisions layout, exercise feedback for a nonzero exit, and navigation to a library reference. The reference test checks coverage of all 18 bundled libraries.

## Known limits, and when to change them

| Linux GUI limit | Effect | Upgrade when |
|---|---|---|
| Built-in bitmap font and single-pixel layout units | A program can select a TrueType font with cached glyph masks. The compositor can scale the surface | Complex shaping, automatic fallback or per-output scale is needed |
| Local X11 TrueColor display on the default screen | The X11 client expects 32-bit pixels with standard RGB masks. It connects over a Unix socket | Remote X11, unusual visuals, or multiple X screens are needed |
| Core Wayland pointer and keyboard protocol | Keymaps accept named and hexadecimal symbols. Repeat uses the compositor-provided delay and rate. Clipboard transfers are bounded at 4 KiB | Text entry needs composition or a richer clipboard format |
| Wayland screen canvases pace presentation with compositor frame callbacks | Motion events can update state before the next presentation. Idle callbacks leave the app asleep | Use the same pacing for other window modes if their repaint rate becomes a problem |

| Limit | Why it is fine now | Change when |
|---|---|---|
| Raw pointers support `p[i]` and `&p[i]`. Compile-time lifetime checking covers known origins. | Unchecked raw pointer access can still fail at runtime. | Add checked references, ownership and views with explicit unsafe boundaries. |
| Fixed arrays have compile-time or runtime bounds checks. Raw-pointer indexing has no length to check. | The optimizer removes array checks when it proves the index range. | Carry lengths in checked heap views. |
| Global arrays and structs are stored in the `.exe` (zeros included); the one-section layout cannot have zero-filled memory | Small tables cost little | Large global buffers; allocate them at start-up instead |
| Local arrays live on the 8 MiB stack | A 4 MB local array works (tested) | Larger data; same fix as above |
| Functions cannot return arrays or structs | Passing one in by reference does the same job | Returning small structs by value is wanted |
| `extern` functions cannot take variable argument lists | Most of the Windows API works, callbacks included | `wsprintf`-style functions are needed |
| Paths in `filesystem` are limited to 1,023 UTF-16 units and do not add the `\\?\` long-path prefix | Ordinary paths are far shorter | Paths over 260 characters on systems without long-path support |
| Command-line splitting knows only spaces and double quotes; no `\"` escapes (the text itself is read with `GetCommandLineW` and converted to UTF-8) | Paths and words in any language work | Arguments containing quote characters are needed; add the full Windows quoting rules |
| `read_line` cuts lines longer than its `char` array; the rest of the line is skipped | Callers choose the array size | Arbitrarily long lines are needed; add a growing buffer once there is heap memory |
| Files are text only: no binary reads, seeking or file size | Line-based tools work | Binary formats are needed |
| One function per name; no overloading | Library functions take `long` or `double`, which accept every smaller type | Separate `int` and `long` versions are wanted under one name |
| `(float)` of an integer beyond 2^53 rounds twice (via double) | Such values are rare; error at most one float step | Exact float conversions of huge integers matter |
| `float` expressions keep double precision until stored | Like C with `FLT_EVAL_METHOD` 1; results can differ from strict single precision in the last digit | Bit-exact single precision is required |
| Floating to integer casts of out-of-range values give the hardware's value (`0x8000...`) | Same as C (undefined there) | Checked conversions are wanted |
| Every value lives in memory, no register allocation | Output stays readable line by line | Speed matters more than readability; add an optimizing mode, keep the plain one |
| Symbol and function lookup is linear | Programs have tens to hundreds of names | Thousands of names make compilation noticeably slow |
| Arena memory is never freed | One compilation per process | `rzc` compiles many files in one process |
| After a syntax error, `rzc` skips to the brace that closes the broken item (or its `;`), falling back to the next line that starts in column 1 when braces do not balance, and does not type-check | Unindented code (common for beginners) gives only the real errors | Errors inside a block that also loses a brace may still cascade |
| Hover and Go to Definition treat a local as visible from its declaration to the end of its function, not its block | Shadowing inside one function is rare | Precise block scopes: print block spans in `--symbols` |
| Errors are printed in checking order (structs, globals, signatures, then function bodies), not sorted by line | Editors sort them; each has its position | Long command-line output where order matters |
| Modules share one namespace | Small programs; clashes are reported with both locations | Libraries grow enough that names collide |
| One RWX section, no ASLR, fixed base 0x140000000 | Smallest files; same layout as the asm project | Programs that handle untrusted input; add a paged layout like the asm project's `paged` option |
| Integer overflow wraps; integer division by zero ends the program with 0xC0000094 | Same as the hardware | Checked arithmetic is wanted |
| Default and `-O` use the x86-64 baseline (SSE2, x87); `-march=znver3` permits BMI2, scalar AVX and AVX2 | Portable builds retain their CPU requirements | Add further instruction selection only with a measured gain |
| `gui` has no scrolling, no clipboard or text selection, no keyboard focus moves (Tab), and one window per process | Settings panels and tools fit in one window | Long lists or forms: add a scroll container; text editing beyond one field: add selection and the clipboard |
| `gui` keeps element state by call order, up to 1,024 elements, 8,192 drawing commands and 65,536 UTF-16 characters per frame; past that, animations are shared and the extra commands or text are dropped | A full settings window uses 54 commands | Dynamic lists that insert elements in the middle: key state by an id the program passes |
| While the user drags the window border, `gui` cannot run the program's frame (Windows runs its own sizing loop), so the content stretches only after the drag | The frame is redrawn as soon as the drag ends | Smooth live resizing is wanted: render from `WM_SIZE` with the last frame's commands |
| `http` HTTPS: one certificate per address (no SNI selection), no client certificates, TLS 1.3 key updates from the client are passed back into the handshake but untested | One site per address is the common case | Several domains on one address: add SNI and a certificate table |
| `http`: no chunked request bodies (501), no HTTP/2, no compression, no `Range`, paths are not percent-decoded, at most 64 routes and 8 addresses, static files are read whole into memory per request | Typical API and small-site traffic is covered | Uploads from clients that stream, large downloads (add `TransmitFile`), or HTTP/2 |
| Channels carry `long` only and `channel_select` only receives | Pointers cast to `long` carry any data; sending usually happens in a loop of its own | Typed channels need generics; a select that also sends needs a waiter list per channel |
| Windows only | The output is a Windows PE file | Another OS is needed: new `platform/` folder for `rzc`, new header and system calls for the output |
