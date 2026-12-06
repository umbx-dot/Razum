# Benchmarks

Compiler and library timings. Each section gives the platform and the work measured.

## Project build performance

Median times for the example manifest on Ryzen 7 5700X. Cold runs start with an empty dependency cache.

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

### Large manifest builds

| Driver and compiler | Cold build | No-op rebuild | One-file rebuild |
|---|---:|---:|---:|
| Original driver, automatic encoder | 112.34 ms | 13.68 ms | 113.36 ms |
| Single-pass driver, automatic encoder | 109.10 ms | 10.71 ms | 109.89 ms |
| Single-pass driver, NASM-only compiler | 268.75 ms | 10.62 ms | 267.14 ms |

### Per-target invalidation

| Workload | Whole-project key | Per-target input receipts |
|---|---:|---:|
| Cold build | 114.73 ms | 116.72 ms |
| No-op rebuild | 10.72 ms | 5.45 ms |
| One-file rebuild | 113.79 ms | 12.74 ms |
| Targets rebuilt after edit | 64 | 1 |

## Parallel project compilation

64 executable targets import the same modules. A change to one source rebuilds one target.

| Workload | 0.3.0 driver | Batched serial | Batched parallel |
|---|---:|---:|---:|
| Cold build | 117.08 ms | 47.83 ms | 17.35 ms |
| No-op rebuild | 4.00 ms | 3.84 ms | 3.77 ms |
| One-file rebuild | 11.41 ms | 10.95 ms | 10.73 ms |

## 64-target compiler regression

Arch Linux. The fixture checks the cold, no-op, and one-file rebuild counts.

| Workload | v0.3.1 | Development |
|---|---:|---:|
| Cold build | 17.79 ms | 17.19 ms |
| No-op rebuild | 3.84 ms | 3.87 ms |
| One-file rebuild | 11.07 ms | 10.82 ms |

## Razum project driver performance

Native Arch Linux. The comparison uses the same compiler for both driver builds.

| Workload | Previous driver | Razum driver |
|---|---:|---:|
| 4,096-target compiler-args | 28.556 ms | 7.312 ms |
| 64-target cold build | 17.720 ms | 16.510 ms |
| 64-target no-op rebuild | 3.700 ms | 3.510 ms |
| 64-target one-file rebuild | 10.750 ms | 10.660 ms |

## TOML reader performance

Native Arch Linux. Manifest parsing is measured separately from a full build.

| Workload per 1,000 parses | v0.3.2 | Razum reader |
|---|---:|---:|
| 1 target | 2.767 ms | 1.464 ms |
| 64 targets | 67.587 ms | 38.537 ms |
| 512 targets | 544.498 ms | 307.202 ms |

## Checked buffer performance

Native Arch Linux. Plain and optimized builds run the same checked operations.

| Workload | Plain | -O |
|---|---:|---:|
| Checked text, early search | 0.408 ms | 0.461 ms |
| Checked text, late search | 16.489 ms | 15.469 ms |
| Checked text, owned copy | 240.892 ms | 194.050 ms |
| Checked file buffers, 64 MiB total | 19.568 ms | 19.164 ms |

## Library performance

Elapsed times are in milliseconds. Archive, network, and GUI entries use the workloads named in the table.

### Windows and Linux baseline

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

### Discord transport regression

| Workload | Windows before → after | WSL before → after |
|---|---:|---:|
| HTTP loopback | 51.643 → 52.067 | 66.445 → 66.802 |
| SHA-256 | 14.288 → 14.518 | 276.947 → 276.368 |
| AES-GCM | 4.350 → 4.349 | 34.103 → 34.536 |
| Process capture | 209.908 → 210.250 | 78.164 → 68.266 |

### Linux channel wakeups

| Capacity | Timed values | Time before → after | Waits before → after | Wakes before → after | Empty wakes before → after |
|---:|---:|---:|---:|---:|---:|
| 0 | 40,000 | 1,952.216 → 1,969.595 ms | 28,203 → 11,393 | 48,526 → 12,780 | 37,712 → 4,170 |
| 1 | 40,000 | 1,967.056 → 1,955.044 ms | 18,344 → 11,064 | 39,760 → 12,418 | 31,065 → 4,106 |
| 256 | 250,000 | 505.296 → 198.262 ms | 17,723 → 10,798 | 39,572 → 12,386 | 31,293 → 4,955 |
| 4,096 | 250,000 | 486.583 → 181.702 ms | 17,838 → 6,366 | 39,614 → 7,133 | 31,266 → 2,221 |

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

Native Arch Linux on Ryzen 7 5700X. Each program ran with the same input across compilers.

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

## Compiler frontend performance

Native Arch Linux. Tokenizing bundled libraries scans 813,488 bytes. The other rows time the full compiler check.

| Workload | C lexer | Razum lexer |
|---|---:|---:|
| Tokenize bundled libraries | 39.289 ms | 14.445 ms |
| Check Hello World | 2.877 ms | 2.426 ms |
| Check Learn server | 47.357 ms | 36.327 ms |
| Check Rasm | 14.757 ms | 10.777 ms |

## Compiler parser performance

Native Arch Linux. Both compilers use the Razum lexer. Each row is the median of 21 compiler checks.

| Workload | C parser | Razum parser |
|---|---:|---:|
| Parse and check Hello World | 2.376 ms | 2.436 ms |
| Parse and check Learn server | 36.622 ms | 37.324 ms |
| Parse and check Rasm | 10.914 ms | 11.598 ms |

## Compiler build baseline on Arch Linux

Fresh output on native Arch Linux. Each command includes its own process startup.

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

### Experimental internal backend

| Source | Mode | NASM backend (ms) | Internal backend (ms) | NASM bytes | Internal bytes |
|---|---|---:|---:|---:|---:|
| examples/hello.rz | plain | 5.577 | 2.090 | 728 | 258 |
| examples/hello.rz | -O | 5.469 | 2.037 | 728 | 258 |
| tests/encoder/internal_program.rz | plain | 5.651 | 2.118 | 840 | 330 |
| tests/encoder/internal_program.rz | -O | 5.679 | 2.099 | 840 | 318 |

### Shared Windows and Linux payload

| Source | Mode | NASM backend (ms) | Internal backend (ms) | NASM bytes | Internal bytes |
|---|---|---:|---:|---:|---:|
| examples/hello.rz | plain | 5.430 | 2.064 | 728 | 260 |
| examples/hello.rz | -O | 5.482 | 2.061 | 728 | 260 |
| tests/encoder/internal_program.rz | plain | 5.687 | 2.170 | 840 | 338 |
| tests/encoder/internal_program.rz | -O | 5.718 | 2.144 | 840 | 326 |

### Integer control flow and standalone coverage

| Mode | NASM build | Built-in build | NASM ELF | Built-in ELF |
|---|---:|---:|---:|---:|
| Plain | 6.256 ms | 2.157 ms | 1,024 bytes | 574 bytes |
| `-O` | 6.284 ms | 2.189 ms | 1,008 bytes | 570 bytes |

### Encoding existing optimized functions

| Mode | NASM build | Built-in build | NASM ELF | Built-in ELF |
|---|---:|---:|---:|---:|
| Plain | 4.718 ms | 0.845 ms | 888 bytes | 899 bytes |
| `-O` | 5.006 ms | 0.879 ms | 1,008 bytes | 1,023 bytes |

### Native console arguments

| Mode | Before | Built-in | ELF size before → built-in |
|---|---:|---:|---:|
| Plain | 4.399 ms | 0.764 ms | 680 → 693 bytes |
| `-O` | 4.333 ms | 0.798 ms | 680 → 693 bytes |
| `-march=znver3` | 4.361 ms | 0.790 ms | 680 → 693 bytes |

### Native buffered output

| Mode | Previous compiler with NASM | Built-in | ELF size before → built-in |
|---|---:|---:|---:|
| Plain | 7.100 ms | 2.580 ms | 1,248 → 4,159 bytes |
| `-O` | 7.110 ms | 2.526 ms | 1,224 → 4,159 bytes |
| `-march=znver3` | 7.156 ms | 2.509 ms | 1,224 → 4,159 bytes |

### Native relocatable objects

| Workload | NASM path | Built-in | Object size before → built-in |
|---|---:|---:|---:|
| Mixed-language ABI fixture | 7.109 ms | 1.145 ms | 6,016 → 2,816 bytes |
| Encoder object | 219.729 ms | 13.479 ms | 119,056 → 49,824 bytes |

### Cross-target builds

| Target | Cold | No-op | One-file edit |
|---|---:|---:|---:|
| Linux x86-64 | 51.05 ms | 3.32 ms | 4.39 ms |
| Windows x86-64 | 51.54 ms | 3.36 ms | 4.63 ms |

### Native Linux shared libraries

| Mode | NASM and system linker | Built-in | ELF size before → built-in |
|---|---:|---:|---:|
| Plain | 10.443 ms | 1.128 ms | 15,696 → 5,288 bytes |
| `-O` | 11.417 ms | 1.205 ms | 16,632 → 5,288 bytes |
| `-march=znver3` | 11.495 ms | 1.236 ms | 16,632 → 5,288 bytes |

### Native Windows DLLs

| Mode | NASM path | Built-in | DLL size before → built-in |
|---|---:|---:|---:|
| Plain | 9.714 ms | 2.948 ms | 2,280 → 3,072 bytes |
| `-O` | 9.580 ms | 2.973 ms | 2,304 → 3,072 bytes |
| `-march=znver3` | 9.303 ms | 2.888 ms | 2,296 → 3,072 bytes |

### Directory input invalidation

| Build | Before | Directory receipts | Targets rebuilt |
|---|---:|---:|---:|
| Cold | 49.78 ms | 51.58 ms | 64 → 64 |
| No-op | 3.97 ms | 4.93 ms | 0 → 0 |
| One imported-file edit | 50.96 ms | 6.39 ms | 64 → 1 |

### Native standard input

| Mode | Numeric fixture build before → after | Executable size before → after |
|---|---:|---:|
| Plain | 9.891 → 2.755 ms | 2,320 → 4,125 bytes |
| `-O` | 9.403 → 2.713 ms | 2,312 → 4,125 bytes |
| `-march=znver3` | 9.886 → 2.668 ms | 2,312 → 4,125 bytes |

### Runtime array bounds

| Loop bound | Prior compiler | With bounds checks | ELF byte comparison |
|---|---:|---:|---|
| Array length | 45.649 ms | 45.993 ms | Identical |
| Separate runtime parameter set to the array length | 45.301 ms | 45.619 ms | Includes a check per access |

### Compact Linux executables

| Fixture | Arch native `-O` size before → after | Compile median before → after |
|---|---:|---:|
| Numeric standard input | 4,125 → 2,453 bytes | 2.708 → 2.711 ms |
| Initialized globals and data pointers | 9,002 → 5,482 bytes | 0.739 → 0.747 ms |
| Heap allocator | 4,224 → 1,568 bytes | 0.946 → 0.932 ms |

### Generated small integer operations and lookup tables

| Optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Arrays and structs | 11.016 → 3.332 ms | 3,864 → 3,977 bytes |
| Optimizer semantics | 8.958 → 3.036 ms | 2,552 → 2,635 bytes |
| Fibonacci | 6.720 → 2.546 ms | 1,208 → 1,281 bytes |

### Generated packed SSE2

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Integer loop | 5.692 → 2.218 ms | 984 → 1,073 bytes |
| Mandelbrot | 8.038 → 2.396 ms | 2,008 → 2,096 bytes |
| Loop optimization fixture | 16.961 → 3.343 ms | 5,488 → 5,683 bytes |

### Generated Zen 3 AVX2

| Zen 3 build | Before → after | Executable size before → after |
|---|---:|---:|
| Integer loop | 5.888 → 2.218 ms | 1,048 → 1,105 bytes |
| Mandelbrot | 6.961 → 2.213 ms | 1,896 → 1,976 bytes |
| Loop optimization fixture | 15.690 → 3.319 ms | 5,704 → 5,947 bytes |

### Native text and filesystem runtime

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Text library | 12.717 → 3.350 ms | 4,000 → 4,141 bytes |
| Binary file buffers | 20.645 → 7.200 ms | 6,664 → 6,854 bytes |
| Portable filesystem | 49.757 → 8.640 ms | 16,056 → 16,462 bytes |
| JSON library | 69.888 → 8.777 ms | 20,712 → 21,577 bytes |

### Native thread and channel runtime

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Threads and channels | 27.932 → 7.573 ms | 10,024 → 10,251 bytes |
| Parallel output | 15.941 → 6.099 ms | 3,760 → 3,904 bytes |
| Linux channel wake | 23.154 → 7.277 ms | 7,400 → 7,607 bytes |

### Native byte arithmetic and buffer operations

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Ed25519 signatures | 81.742 → 20.786 ms | 32,088 → 32,709 bytes |
| Local DNS | 118.259 → 22.339 ms | 26,448 → 27,409 bytes |
| Linux offscreen graphics | 267.340 → 29.493 ms | 76,880 → 78,060 bytes |

### Native Linux hardware cryptography

| Portable optimized build | Before → after | Executable size before → after |
|---|---:|---:|
| Crypto library | 236.106 → 25.455 ms | 60,408 → 61,620 bytes |
| Hardware GCM | 32.970 → 7.297 ms | 11,064 → 11,408 bytes |
| PFX load | 279.439 → 29.137 ms | 77,616 → 78,935 bytes |

### Native HTTP and HTTPS servers

| Fixture | NASM → built-in compile time | Executable size before → after |
|---|---:|---:|
| Linux HTTP server | 1,435.411 → 57.750 ms | 171,768 → 174,934 bytes |
| HTTPS server | 1,211.663 → 52.819 ms | 156,872 → 159,802 bytes |
| Learning site | 1,407.358 → 62.855 ms | 160,048 → 163,356 bytes |

### Native embedded helper payloads

| Portable optimized build | NASM → built-in compile time | Executable size before → after |
|---|---:|---:|
| Linux HTTPS client | 110.624 → 36.424 ms | 37,896 → 38,319 bytes |
| Linux archive probe | 111.556 → 8.530 ms | 40,736 → 41,182 bytes |

### Native user assembly

| Portable optimized build on Arch | NASM → built-in compile time | Executable size before → after |
|---|---:|---:|
| Module assembly | 6.410 → 2.582 ms | 1,200 → 1,294 bytes |
| Packed double loops | 13.324 → 3.358 ms | 4,616 → 4,747 bytes |
| Windows inline assembly cross-build | 9.317 → 2.613 ms | 2,468 → 3,584 bytes |

## Current compiler benchmarks

Windows 11 on Ryzen 7 5700X. Measurements include process startup.

| Workload | Before `-O` | After `-O` | Before Zen 3 | After Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|---:|
| Mandelbrot | 116.52 | 115.98 | 57.29 | 57.52 | 207.01 | 206.61 | 207.33 |
| Integer loop | 98.62 | 99.15 | 50.63 | 50.55 | 90.66 | 90.51 | 59.17 |
| Quicksort | 337.81 | 337.79 | 338.00 | 338.08 | 394.95 | 396.91 | 307.09 |
| Collatz | 329.45 | 329.81 | 330.11 | 331.33 | 341.69 | 339.52 | 294.26 |
| Fibonacci (runtime input 38) | 3.10 | 3.12 | 3.00 | 3.25 | 45.45 | 45.47 | 81.71 |
| Sieve | 204.61 | 204.67 | 203.92 | 204.66 | 183.91 | 184.81 | 202.41 |

### Register allocation under pressure

| Probe | Target | Windows before → after | WSL before → after |
|---|---|---:|---:|
| Register pressure | `-O` | 422.10 → 122.72 | 399.33 → 109.89 |
| Register pressure | `-march=znver3` | 422.22 → 122.79 | 396.83 → 109.97 |
| Quicksort with explicit keys | `-O` | 312.63 → 312.33 | 329.74 → 334.90 |
| Quicksort with explicit keys | `-march=znver3` | 313.04 → 311.25 | 329.62 → 332.32 |

### WSL compiler measurements

| Workload | Portable `-O` before → after | Zen 3 before → after | C |
|---|---:|---:|---:|
| Mandelbrot | 115.56 → 115.44 | 56.54 → 56.28 | 206.39 |
| Integer loop | 97.33 → 97.48 | 49.52 → 49.56 | 89.44 |
| Quicksort | 332.29 → 332.68 | 333.08 → 334.85 | 411.56 |
| Collatz | 328.89 → 329.42 | 329.41 → 328.85 | 341.05 |
| Fibonacci (runtime input 38) | 0.60 → 0.56 | 0.59 → 0.66 | 40.92 |
| Sieve | 242.26 → 246.94 | 237.85 → 251.33 | 228.07 |

## Masked double loops

Windows 11. The Mandelbrot timings compare portable and target-specific vector code.

| Build | Median elapsed time | Executable bytes |
|---|---:|---:|
| Previous portable `-O` | 243.82 ms | 1,992 |
| Portable `-O` with SSE2 | 119.03 ms | 2,608 |
| Previous `-march=znver3` | 244.40 ms | 1,976 |
| `-march=znver3` with AVX2 | 59.51 ms | 2,488 |
| C | 211.07 ms | 38,747 |
| C++ | 215.64 ms | 38,747 |
| Rust | 212.46 ms | 1,230,291 |

### Quicksort load-reuse experiment

| Workload | Target | Windows before → after | WSL before → after |
|---|---|---:|---:|
| Quicksort benchmark | `-O` | 341.92 → 313.41 | 333.54 → 331.59 |
| Quicksort benchmark | `-march=znver3` | 340.26 → 313.44 | 334.36 → 331.76 |
| Bundled Quicksort probe | `-O` | 134.50 → 137.58 | 136.69 → 137.38 |
| Bundled Quicksort probe | `-march=znver3` | 132.63 → 136.31 | 137.89 → 137.30 |

## Inlining and loop invariants

Windows 11 on Ryzen 7 5700X. The workloads use the same inputs before and after the optimizer changes.

| Workload | Before `-O` | After `-O` | Before Zen 3 | After Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|---:|
| Library `min` in the loop | 332.54 | 133.64 | 330.90 | 132.67 | | | |
| Invariant signed division | 155.09 | 24.92 | 155.29 | 25.10 | | | |
| Quicksort | 338.87 | 339.09 | 341.24 | 340.80 | 400.52 | 406.46 | 311.80 |
| Mandelbrot | 238.91 | 243.01 | 239.93 | 242.27 | 207.82 | 208.98 | 210.97 |
| Integer loop | 99.68 | 99.10 | 51.46 | 51.38 | 91.72 | 91.31 | 59.95 |

## Loop optimization

Windows 11. The programs produce identical output before and after the compiler changes.

| Workload | Before `-O` | After `-O` | Before Zen 3 | After Zen 3 | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|
| Integer loop | 175.30 | 98.46 | 175.50 | 50.96 | 90.44 | 58.61 |
| Mandelbrot | 325.23 | 238.16 | 282.73 | 237.89 | 207.74 | 206.40 |

## Compiler optimization on Zen 3

Windows 11. Median elapsed time over five runs after a warm-up.

| Workload | Old `-O` | New `-O` | New Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|
| Collatz | 516.86 | 329.18 | 330.37 | 339.50 | 339.67 | 293.93 |
| Fibonacci (runtime input 38) | 146.94 | 3.07 | 3.23 | 45.94 | 46.52 | 81.51 |
| Integer loop | 204.74 | 175.58 | 175.25 | 90.90 | 91.25 | 58.73 |
| Mandelbrot | 480.25 | 325.49 | 283.00 | 206.66 | 206.57 | 206.79 |
| Quicksort | 339.92 | 337.66 | 340.80 | 396.94 | 395.63 | 306.79 |
| Sieve | 222.54 | 206.37 | 216.36 | 184.77 | 188.85 | 203.64 |
