# Platforms

Razum runs on Windows x86-64 and Linux x86-64 and ARM64. The compiler can target all three systems. The [installation guide](install.md) covers release requirements, and the [command-line reference](command-line.md) covers output options.

## What works where

| | Windows 10/11 x64 | Linux x86-64 |
|---|---|---|
| Building `rzc` | `.\build.ps1` (GCC from MSYS2 or MSVC) | `./build.sh` (GCC or Clang) |
| Output | PE `.exe` and DLLs | Static ELF executables and shared `.so` libraries |
| Language, `-O`, `import` of your own modules | yes | yes |
| `stdio`, `text`, `math`, `array`, `json`, `time` | yes | yes |
| `program` (`main(string args[])`, `new`, `free`) | yes | yes |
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

## Linux RISC-V 64-bit preview

Source builds can cross-compile standalone `linux-riscv64` ELF executables. The preview supports scalar integer and floating-point arithmetic, casts, short-circuit logic, loops, and scalar calls. Fixed-length arrays, owned arrays, and checked slices support scalar numeric and boolean elements. Run the program on RISC-V Linux or under QEMU user-mode emulation.

```sh
rzc hello.rz --target linux-riscv64 -O -o hello-riscv64
qemu-riscv64 ./hello-riscv64
rz build --platform linux-riscv64
```

Local arrays support list initialization, `.length`, and checked indexed reads and writes. Unspecified elements are zero. Owned arrays and owned pointers support `new`, `free`, moves, replacement, automatic cleanup, and borrowed or mutable slices. A returned borrow can name its source parameter with `from`. The stack frame limit is 1 MiB per function.

The Linux runtime supports `main(string args[])`, environment lookup, line and numeric input, and console output for text, characters, booleans, integers, and floating-point values. It includes `switch`, writable initialized and zero-fill globals, string-initialized character arrays, local and owned records with caller-storage returns, aggregate copies, maps, function values and indirect calls, shared `math` modules with RV64D scalar rounding and dynamic `fcsr` rounding modes, inline and imported RV64 assembly, filesystem/JSON/crypto leaf helpers (software AES/GCM), GUI pixel rendering, RV64A atomics/futexes/`clone` with synchronized console output, networking, and the monotonic clock. The general Linux fixture audit passes **92 of 92 (100%)** fixtures in both plain and `-O` modes under `qemu-riscv64`. The preview targets the little-endian LP64D ABI and supports `-S`/`--asm` listings plus relocatable `.o` objects and `.so` shared libraries with C ABI headers. A native RISC-V bootstrap snapshot and real-hardware verification remain before release. [RISC-V ELF ABI](https://riscv-non-isa.github.io/riscv-elf-psabi-doc/) · [QEMU user-mode documentation](https://www.qemu.org/docs/master/user/main.html)

## How the source is split

| Where | Windows | Linux |
|---|---|---|
| The compiler's own file and process code | `compiler/rzc/platform/windows/` | `compiler/rzc/platform/linux/` |
| Which target `rzc` writes | `host_target()` in `compiler/rzc/platform/<system>/host_target.c` | the same |
| Program headers and start | `codegen/emit_pe_header.c`, `emit_entry_point.c`, import, export and relocation tables | `codegen/emit_elf_header.c`, `emit_linux_entry_point.c` |
| Library code | files under a folder named `windows/` | files under a folder named `linux/` |

CMake compiles only `compiler/rzc/platform/<host>/`. In the libraries, any file below a folder named `windows` or `linux` belongs to that system only; the other system never loads it. The routines in both folders have the same names (`rz@write`, `rz@read_line`, `rz@allocate`, ...) and the same register rules, so everything above them, every `.rz` file of `stdio`, `text`, `math` and `array`, is shared. The `windows` library itself is a folder named `windows`, so it disappears from Linux programs by the same rule.

## Reserved names

`windows` and `linux` are folder names with a meaning (see above), and `import windows;` and `import linux;` always load the built-in libraries, never a folder of yours. When a module is checked on its own and it sits inside a `windows/` or `linux/` folder, the files of the parent folder are loaded too, so `filesystem/file/linux/open.rz` sees the `File` struct from `filesystem/file/file.rz`.

The `linux` library holds what Linux library code needs: `long system_call(long number, long first, long second, long third, long fourth)` (an `asm` block around the `syscall` instruction that keeps `rsi` and `rdi`) and constants such as `SYS_OPEN`, `O_CREAT`, `SEEK_SET`. It is to Linux what the `windows` library is to Windows.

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

`main(string args[])` reads `argc` and `argv` from the stack the kernel prepared, so arguments arrive exactly as the shell split them. Line ends are `\n` on Linux and `\r\n` on Windows.

razum code keeps the Windows x64 calling convention on both systems (arguments in `rcx`, `rdx`, `r8`, `r9`, 32 bytes of shadow space, `rbx`, `rsi`, `rdi`, `r12`-`r15` and `xmm6`-`xmm15` preserved). On Linux, direct C library calls would need the System V convention. The HTTPS client keeps the outer executable static and runs an embedded backend in a separate process, where the system C library and libcurl use their native ABI and thread-local storage.

## Linux desktop sessions

`gui_open` tries the native Wayland socket when `WAYLAND_DISPLAY` is set, then falls back to a local X11 socket from `DISPLAY`. Wayland uses the standard `xdg-shell` and `wl_shm` protocols. This is the path for GNOME/Mutter, KDE/KWin, and Hyprland Wayland sessions. Xfce and other X11 sessions use the X11 path. The app needs the display server for its session and has no dependency on GTK, Qt, libX11, or libwayland. [Wayland wire protocol](https://wayland.freedesktop.org/docs/book/Protocol.html) · [XDG shell](https://wayland.app/protocols/xdg-shell)

WSLg worked with both paths. Native Wayland was tested with `DISPLAY` unset. X11 was tested through WSLg's XWayland with `WAYLAND_DISPLAY` unset. GNOME, KDE, Hyprland, and Xfce have not been tested individually. [GUI details](libraries.md#gui)

## Tests per platform

The Windows checks cover native executables, DLLs, and installer upgrades. The Linux checks include ELF output and GUI tests under X11 and Wayland. See [development checks](development.md#verify-a-change) to run the full suite from the companion checkout.
