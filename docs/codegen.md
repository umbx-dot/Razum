# Rasm and compiler output

`rzc` lowers Razum source to x86-64, AArch64, or RISC-V64 code. Rasm assembles it and writes the executable, object, or shared library directly.

## Built-in x86-64 backend

Rasm is part of the compiler. A fresh x86-64 source build uses a checked-in Rasm object to build a seed compiler. The seed then rebuilds Rasm and the frontend from Razum source. Use `RZ_SEED` to choose another seed and `RZ_SEED_SHA256` to check its digest. [Build instructions](development.md#build-from-source)

| Output | Linux | Windows |
|---|---|---|
| Executable | ELF | PE `.exe` |
| Shared library | `.so` | `.dll` |
| Relocatable object | ELF `.o` | COFF `.obj` |

Use a normal build command to produce a binary. Add `-O` to enable portable optimization. [Optimization options](optimizer.md)

```sh
rzc hello.rz -O -o hello
```

## User assembly

Use `asm { ... }` for inline x86-64 code. Rasm supports common Intel-style instructions, labels, data and section directives, and macro preprocessing. [Assembly reference](assembly.md)

Linux ARM64 supports [native inline and imported assembly](assembly.md#linux-arm64).

```sh
rzc hello.rz --asm
rzc hello.rz -S
```

`--asm` keeps the assembly beside the binary. `-S` emits the listing alone. On x86-64 the listing uses NASM syntax. On ARM64 it shows encoded `.inst` words with file offsets, labels, frame slots and data ranges. On RISC-V64 it shows `.word` instructions and frame offsets. ELF relocation records stay in the object. If Rasm encounters an unsupported form, the compiler reports the error and keeps the previous binary.

## Cross-compilation

Use `--target` with `linux-x64`, `linux-arm64`, `linux-riscv64`, or `windows-x64`. A Razum project takes the same names with `rz build --platform`.

```sh
rzc hello.rz --target windows-x64 -o hello.exe
rzc hello.rz --target linux-arm64 -o hello-arm64
rzc hello.rz --target linux-riscv64 -o hello-riscv64
```

Programs that use the archive helper or Linux HTTPS client may need the target's helper embedded in the cross-compiler. Use `RAZUM_CROSS_LINUX_ARCHIVE_BACKEND` and `RAZUM_CROSS_LINUX_HTTPS_BACKEND` at CMake configure time to embed helper executables for the other Linux CPU. Windows builds use these options for Linux ARM64 helpers. For Windows and Linux x86-64 cross builds, use `RAZUM_FOREIGN_ARCHIVE_BACKEND` and `RAZUM_LINUX_HTTPS_BACKEND` as applicable. [Platform support](platforms.md)

For RISC-V64 cross-builds, configure `RAZUM_RISCV64_ARCHIVE_BACKEND` and `RAZUM_RISCV64_HTTPS_BACKEND` with helper executables built for the target system's C library. On a RISC-V64 host, set `RAZUM_CROSS_LINUX_TARGET=linux` or `linux-arm64` to select the CPU of the two `RAZUM_CROSS_LINUX_*` helpers. [Linux RISC-V64](platforms.md#linux-risc-v64)

## File layout

Executables separate executable code, read-only data, and writable data. Objects keep the symbol and relocation records the system linker needs. Rasm uses the target system's executable and object formats.

Use `--object` to produce an object and its C header. Use `--shared` to build a library. Windows DLLs also get a `.def` file. [Link with C or C++](cmake.md)

## Functions and the stack frame

The target ABI defines registers, stack alignment, and return values. Use the generated header for function and callback declarations. [Native ABI](projects.md#native-abi) · [CMake integration](cmake.md)

Arrays are contiguous. Struct fields follow declaration order, with padding for alignment. The generated C header is the interface for a foreign caller. Rebuild the caller when an exported type or function changes.

## DLLs

Export functions or data with `export`. A Windows DLL may define `DllMain` to receive load and thread notifications. Use an `extern "dll_name"` declaration to import a function. [Language reference](language.md#making-a-dll)

## Linking library code

The compiler includes the bundled libraries it needs for a program. User assemblies can provide code or data in named sections. Foreign linkers can consume relocatable objects; use CMake when your project mixes several languages or needs a native linker. [Project manifests](projects.md) · [CMake integration](cmake.md)

## 32-bit Linux targets

Rasm includes a native [ELF32 backend](../compiler/rasm/elf/header32.rz) for 15 32-bit Linux targets across 9 ABI families, enabled by default in all seeded builds (`-DRAZUM_LINUX32=ON`). It writes standalone static ELF executables, relocatable `.o` objects ([`object/elf32.rz`](../compiler/rasm/object/elf32.rz)), pure-PIC shared `.so` libraries with zero `DT_TEXTREL` ([`shared/elf32.rz`](../compiler/rasm/shared/elf32.rz)), C ABI headers, and `-S`/`--asm` listings without an external assembler or linker.

```sh
rzc hello.rz --target linux-armv7l -O -o hello-arm
rzc api.rz --target linux-i686 --object -o api.o
rzc api.rz --target linux-powerpc --shared -o libapi.so
rz build --platform linux-i486
```

`--target` and `rz --platform` accept `linux-` followed by one of these CPU names. Variants in a row share a baseline integer instruction set:

| CPU names | ABI and verification |
|---|---|
| `i486`, `i586`, `i686` | x86-32 SysV, little-endian. Native x86-32 host execution (`gcc -m32` `.o`/`.so`/`dlopen`) and QEMU 486, Pentium, Pentium II |
| `armv4l`, `armv5l`, `armv6l`, `armv7l` | ARM state, soft-float EABI, little-endian. Native Raspberry Pi 5 ARM32, `ld.lld`, and QEMU SA1100, ARM926, ARM1176, Cortex-A9 |
| `mips`, `mipsel` | MIPS32 O32, big and little-endian. `ld.lld` and QEMU 4Kc |
| `powerpc`, `powerpc-440fp` | PowerPC32 SysV, big-endian. `ld.lld` (`-shared`) and QEMU 750, 440EP |
| `m68k`, `sh4`, `sparc` | Big-endian m68k, little-endian SH-4, big-endian SPARC V8. QEMU 68040, SH7750R, MicroSPARC-II |
| `arc700` | ARC700 little-endian. Byte-exact against GNU `as -mcpu=arc700`; runtime execution unverified |

All 15 targets share the full non-GUI Linux runtime: `stdio`, `text`, `math` (IEEE-754 binary32/binary64 soft-float), `array`, `json`, `time`, `crypt`, `filesystem`, `process`, `net`, `threads` (64-bit atomics and `clone`), `http` server, `linux` syscalls, owned allocations, checked slices, function values, compact records, and up to 1 MiB stack frames. Exported functions in `.o` and `.so` libraries emit per-ABI native C-ABI entry thunks ([`linux32/thunk.rz`](../compiler/rasm/linux32/thunk.rz)) so C callers can link and call Razum exports and read exported globals directly. Failed bounds checks exit with status 101, and integer division by zero exits with status 136.

References include the [ELF program header](https://gabi.xinuos.com/elf/07-pheader.html), the [Arm ELF ABI](https://github.com/ARM-software/abi-aa/blob/main/aaelf32/aaelf32.rst) and [Linux system call conventions](https://man7.org/linux/man-pages/man2/syscall.2.html).
