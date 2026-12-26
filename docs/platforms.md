# Platforms

Razum runs on Windows x86-64 and Linux x86-64, ARM64 and RISC-V64, and cross-compiles out of the box to **30 targets** with zero external tools: 3 Windows targets (`windows-x64`, `windows-386`, `windows-arm64`), 5 64-bit Linux targets (`linux-x64`, `linux-arm64`, `linux-riscv64`, `linux-loong64`, `linux-s390x`), 17 32-bit Linux targets across 11 ABI families (including `linux-riscv32` and `linux-loong32`), all 4 Android ABIs (`android-arm64`, `android-x64`, `android-armv7`, `android-x86`), and WebAssembly (`wasip1-wasm`). The [installation guide](install.md) covers release requirements, and the [command-line reference](command-line.md) covers output options.

## What works where

| | Windows 10/11 x64 | Linux x86-64 |
|---|---|---|
| Building `rzc` | `.\build.ps1` (GCC from MSYS2 or MSVC) | `./build.sh` (GCC or Clang) |
| Output | PE `.exe` and DLLs | Static ELF executables and shared `.so` libraries |
| Language, `-O`, `go`, `error`/`panic`, `import ( ... )` | yes | yes |
| `fmt`, `os`, `stdio`, `text`, `math`, `array`, `json`, `time` | yes | yes |
| `program` (`os.Args`, `func main()`, `new`, `free`) | yes | yes |
| `filesystem` | yes | yes (see the differences in [libraries.md](libraries.md#filesystem)) |
| `archive` | yes, with supported system `archiveint.dll` | yes, with system `libarchive.so.13` ([format and runtime details](libraries.md#archive)) |
| `threads` | yes | yes: `clone` and futexes (see [libraries.md](libraries.md#threads)) |
| `process` | yes | yes: the command line is split with the Windows rules and the program started directly, as on Windows (see [libraries.md](libraries.md#process)) |
| `net` | IPv4 and IPv6 TCP, UDP, DNS, ICMP and native raw IP, plus IPv4 neighbor lookup | Same transport API, with Linux raw Ethernet and ARP frames through `AF_PACKET` (see [libraries.md](libraries.md#net)) |
| `http` | HTTP/HTTPS server and verified HTTPS requests and WebSockets through WinHTTP | HTTP/HTTPS server with native Razum TLS. Verified client requests and WSS use the embedded libcurl backend. [Transport requirements](libraries.md#secure-websocket-client) |
| `crypt` | yes | yes: the algorithms in razum, `getrandom` for random bytes (see [libraries.md](libraries.md#crypt)) |
| `gui` | yes, via GDI+ | yes, native Wayland or local X11, with the same widget API and a software renderer |
| `windows`, `winsock` | yes | by definition no: they declare the Windows API itself. Their Linux counterpart is the `linux` library (`system_call`, constants), which in turn is not available on Windows |
| `extern` functions from DLLs | yes | no (an error names the function and its DLL) |
| `--dll` | yes | no |
| `--object` | x64 COFF `.obj` and C ABI header | x64 ELF `.o` and C ABI header |
| `--shared` | DLL, C ABI header and `.def` | `.so` and C ABI header |
| `rz build` | Manifest targets, profiles and locked source packages | Same driver for Linux targets |
| Installer | `razum-setup.exe` | `razum-setup.sh` for glibc or `razum-setup-musl.sh` for Alpine |
| Razum website server | yes | yes: `./website/start.sh` builds and serves the site with the host `rzc` |

Both Linux packages target the same x86-64 Linux kernel ABI. Standalone executables that use only the kernel can run with either userspace. If you use the embedded HTTPS or archive helpers, build with the compiler package for the deployment system's C library. [Installation](install.md#linux)

Tested on Windows 11 build 26200 (GCC 16.2, MSYS2 UCRT64) and Fedora Linux 45 under WSL 2 (GCC 16.2, NASM 3.02, curl, OpenSSL, gawk).

Unicode source, import directory, and output paths in Windows `rzc` require Windows 10 version 1903 or later.

## Linux ARM64

Build a Linux ARM64 executable on any supported host.

```sh
rzc hello.rz --target linux-arm64 -o hello-arm64
rz build --platform linux-arm64
```

On Linux ARM64, run `./build.sh --installer` to build native tools. The native compiler and project driver default to `linux-arm64`. Pass `--target linux-x64` to `rzc` or `--platform linux-x64` to `rz` for an x86-64 build. [Install from source](development.md#build-from-source)

The full applicable Linux suite passed on Debian ARM64 on the Raspberry Pi 5 and Alpine 3.25. All 91 Linux program fixtures passed on the Pi in plain and optimized builds. Integration tests covered the project driver, HTTPS, archives, C linking, X11, and Wayland. [ARM64 assembly](assembly.md#linux-arm64)

Rasm writes ARM64 `.o` and `.so` files directly and `rzc` writes the C header. To use foreign functions declared with `extern` in assembly, emit a `.o` file and pass it to the native linker. Unsized arrays pass their address and signed 64-bit length as separate arguments. [External branches](assembly.md#linux-arm64) · [Arm procedure call standard](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst)

## Linux RISC-V64

The RISC-V64 installer and source build provide native tools that default to `linux-riscv64`. To cross-compile from another host, select the target explicitly.

```sh
rzc hello.rz --target linux-riscv64 -O -o hello-riscv64
rz build --platform linux-riscv64
```

Rasm emits little-endian LP64D executables, relocatable `.o` objects and shared `.so` libraries with C ABI headers. Use `-S` to emit a listing or `--asm` to keep it alongside the binary. The stack frame limit is 1 MiB per function. [RISC-V ELF ABI](https://riscv-non-isa.github.io/riscv-elf-psabi-doc/)

The 92 Linux program fixtures pass in plain and optimized builds under QEMU. Debian 13 provides the glibc package baseline. Alpine 3.25 provides the musl baseline. [Install Razum](install.md#linux) · [Cross-build helpers](codegen.md)

## 32-bit Linux targets

`rzc` and `rz` cross-compile standalone static ELF executables, relocatable `.o` objects, pure-PIC `.so` shared libraries (zero `DT_TEXTREL`, native C-ABI thunks and `.h` headers), and `-S`/`--asm` listings for 17 32-bit Linux targets across 11 ABI families out of the box (no external assembler, linker, or C runtime required):

| Family | Targets (`--target` / `--platform`) | Endianness |
|---|---|---|
| x86-32 | `linux-i486`, `linux-i586`, `linux-i686` (aliases `linux-386`, `linux-x86`) | Little-endian |
| ARM32 (EABI) | `linux-armv4l`, `linux-armv5l`, `linux-armv6l`, `linux-armv7l` (aliases `linux-arm`, `linux-armv7`) | Little-endian |
| RISC-V 32 (RV32IMA) | `linux-riscv32` | Little-endian |
| LoongArch 32 (LA32S) | `linux-loong32` (alias `linux-loongarch32`) | Little-endian |
| MIPS32 (O32) | `linux-mips`, `linux-mipsel` | Big / little-endian |
| PowerPC32 | `linux-powerpc`, `linux-powerpc-440fp` | Big-endian |
| Motorola 68k | `linux-m68k` | Big-endian |
| SuperH SH-4 | `linux-sh4` | Little-endian |
| SPARC V8 | `linux-sparc` | Big-endian |
| Synopsys ARC | `linux-arc700` | Little-endian |

```sh
rzc hello.rz --target linux-armv7l -O -o hello-arm32
rzc api.rz --target linux-i686 --shared -o libapi.so
rz build --platform linux-i486
```

All 17 32-bit Linux targets provide full non-GUI Linux parity (`fmt`, `os`, `stdio`, `text`, `math` with IEEE-754 soft-float, `array`, `json`, `time`, `crypt`, `filesystem`, `process`, `net`, `threads` with 64-bit atomics and `clone`, `http` client & server, `linux` syscalls, `error`/`panic`, automatic memory management, C-ABI `.o`/`.so` interop, `-S`/`--asm` listings, and up to 1 MiB stack frames). GUI support and hosted native 32-bit compiler packages are not included on 32-bit Linux targets.

## Linux LoongArch64 (`linux-loong64`) and IBM Z (`linux-s390x`)

Cross-compile standalone static ELF64 executables directly for LoongArch64 (little-endian `EM_LOONGARCH`, `e_flags = 0x43`) and IBM Z / s390x (big-endian `EM_S390`) with full language, `os`, filesystem, and runtime parity:

```sh
rzc app.rz --target linux-loong64 -O -o app-loong64
rzc app.rz --target linux-s390x -O -o app-s390x
```

## Android

Build standalone static Android executables (for `adb shell` / Termux) or pure-PIC JNI `.so` shared libraries (`DT_SONAME`, zero `DT_TEXTREL`, zero libc/NDK dependency) with full parity across all four Android ABIs:

| Android ABI | Target (`--target` / `--platform`) |
|---|---|
| `arm64-v8a` | `android-arm64` |
| `x86_64` | `android-x64` (alias `android-amd64`) |
| `armeabi-v7a` | `android-armv7` (aliases `android-arm`, `android-armv7l`) |
| `x86` | `android-x86` (alias `android-386`) |

Import `android` for JNI constants (`JNI_VERSION_1_6`, `JNI_OK`, `JniMethod`) and direct `/dev/socket/logdw` Logcat helpers (`android.LogInfo`, `android.LogError`, `android.LogDebug`, `android.LogWarn`, with stderr fallback on desktop Linux):

```sh
rzc native_lib.rz --target android-arm64 --shared -O -o libmyjni.so
rz build --platform android-all
```

## Windows 32-bit (`windows-386`) and Windows ARM64 (`windows-arm64`)

In addition to `windows-x64`, `rzc` and `rz` cross-compile standalone PE32 (`windows-386`, aliases `windows-x86`, `win32`) and PE32+ ARM64 (`windows-arm64`) executables directly with zero external tools and full `os`/filesystem/language parity:

```sh
rzc app.rz --target windows-386 -O -o app32.exe
rzc app.rz --target windows-arm64 -O -o app-arm64.exe
rz build --platform windows-all
```

## WebAssembly (WASI Preview 1)

Build standalone WebAssembly 1.0 `.wasm` modules directly with zero external toolchain (no LLVM or `wasm-ld`) and full language and runtime parity (with WASI stubs where host syscalls do not apply):

```sh
rzc app.rz --target wasip1-wasm -O -o app.wasm
rz build --platform wasip1-wasm
```

Modules import `wasi_snapshot_preview1.fd_write` and `proc_exit`, export `memory`, `_start`, and any `export func` declarations for direct JavaScript/host calls, and run under Node.js (`node:wasi`), Wasmtime, or Wasmer. Aliases: `wasm`, `wasm32`, `wasi`.

## Platform groups (`rz targets`)

Use these aliases with `rz build --platform <group>` (or `rzc --targets` / `rz targets` to inspect all 30 targets):

| Group | Targets |
|---|---|
| `all` | All 30 targets |
| `64bit` | `linux-x64`, `linux-arm64`, `linux-riscv64`, `linux-loong64`, `linux-s390x`, `windows-x64`, `windows-arm64` |
| `linux-all` | All 22 Linux targets (5 64-bit + 17 32-bit) |
| `linux32` | All 17 32-bit Linux targets |
| `windows-all` | `windows-x64`, `windows-386`, `windows-arm64` |
| `android-all` | `android-arm64`, `android-x64`, `android-armv7`, `android-x86` |

## How the source is split

| Where | Windows | Linux |
|---|---|---|
| The compiler's own file and process code | `compiler/rzc/platform/windows/` | `compiler/rzc/platform/linux/` |
| Which target `rzc` writes | `host_target()` in `compiler/rzc/platform/<system>/host_target.c` | the same |
| Program headers and start | `codegen/emit_pe_header.c`, `emit_entry_point.c`, import, export and relocation tables | `codegen/emit_elf_header.c`, `emit_linux_entry_point.c` |
| Library code | files under a folder named `windows/` | files under a folder named `linux/` |

CMake compiles only `compiler/rzc/platform/<host>/`. In the libraries, any file below a folder named `windows` or `linux` belongs to that system only; the other system never loads it. The routines in both folders have the same names (`rz@write`, `rz@read_line`, `rz@allocate`, ...) and the same register rules, so everything above them, every `.rz` file of `stdio`, `text`, `math` and `array`, is shared. The `windows` library itself is a folder named `windows`, so it disappears from Linux programs by the same rule.

## Reserved names

`windows` and `linux` are folder names with a meaning (see above), and `import ( "windows" )` and `import ( "linux" )` always load the built-in libraries, never a folder of yours. When a module is checked on its own and it sits inside a `windows/` or `linux/` folder, the files of the parent folder are loaded too, so `filesystem/file/linux/open.rz` sees the `File` struct from `filesystem/file/file.rz`.

The `linux` library holds what Linux library code needs: `func system_call(number, first, second, third, fourth int) int` (an `asm` block around the `syscall` instruction) and constants such as `SYS_OPEN`, `O_CREAT`, `SEEK_SET`, `SIOCGIFCONF`, and `MSG_PEEK`. It is to Linux what the `windows` library is to Windows.

## The Linux runtime

The regular standalone Linux executable uses static ELF without a C runtime or ELF interpreter. The assembly backend writes an ELF header, two program headers (one loaded segment, readable, writable and executable like the Windows image's one section; and a non-executable stack), then the code and data. It talks to the kernel with `syscall` only:

| Need | System call |
|---|---|
| Output (`rz@write_to`, buffered by the shared `rz@write`) | `write`, repeated until everything is written and retried on `EINTR` |
| Is standard output a terminal (flush at each line end, as on a Windows console) | `ioctl(1, TCGETS)` |
| Input (`rz@read_line`) | `read` from standard input |
| `new` and `free` | `mmap`: blocks of 16 bytes to 32 KiB come from 1 MiB chunks with a free list per power-of-two size; larger blocks get their own `mmap` and `munmap`. Memory from `new` is zeroed, as on Windows |
| Output lock while another thread holds it | `sched_yield` |
| End of the program | `exit_group` with `main`'s result |
| The environment (for `process`) | read from the start stack, after `argv`; only programs that link `rz@environment` store it |

`os.Args` (and optional `func main(args []string)`) reads `argc` and `argv` directly from the stack the kernel prepared, so arguments arrive exactly as the shell split them. Line ends are `\n` on Linux and `\r\n` on Windows.

razum code keeps the Windows x64 calling convention on both systems (arguments in `rcx`, `rdx`, `r8`, `r9`, 32 bytes of shadow space, `rbx`, `rsi`, `rdi`, `r12`-`r15` and `xmm6`-`xmm15` preserved). On Linux, direct C library calls would need the System V convention. The HTTPS client keeps the outer executable static and runs an embedded backend in a separate process, where the system C library and libcurl use their native ABI and thread-local storage.

## Linux desktop sessions

`gui_open` tries the native Wayland socket when `WAYLAND_DISPLAY` is set, then falls back to a local X11 socket from `DISPLAY`. Wayland uses the standard `xdg-shell` and `wl_shm` protocols. This is the path for GNOME/Mutter, KDE/KWin, and Hyprland Wayland sessions. Xfce and other X11 sessions use the X11 path. The app needs the display server for its session and has no dependency on GTK, Qt, libX11, or libwayland. [Wayland wire protocol](https://wayland.freedesktop.org/docs/book/Protocol.html) · [XDG shell](https://wayland.app/protocols/xdg-shell)

WSLg worked with both paths. Native Wayland was tested with `DISPLAY` unset. X11 was tested through WSLg's XWayland with `WAYLAND_DISPLAY` unset. GNOME, KDE, Hyprland, and Xfce have not been tested individually. [GUI details](libraries.md#gui)

## Tests per platform

The Windows checks cover native executables, DLLs, and installer upgrades. The Linux checks include ELF output and GUI tests under X11 and Wayland. See [development checks](development.md#verify-a-change) to run the full suite from the companion checkout.
