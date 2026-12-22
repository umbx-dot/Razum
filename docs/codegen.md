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

## 32-bit Linux development

Rasm has an experimental [ELF32 writer](../compiler/rasm/elf/header32.rz). It keeps code executable, data writable and the stack non-executable. Uninitialized data takes space in memory only. The [ABI definitions](../compiler/rasm/elf/abi32.rz) select byte order, machine ID, flags and instruction alignment.

To test compiler output, build a separate development compiler with a current `rzc` seed.

```sh
./build.sh
cmake -S . -B build/linux32 -DCMAKE_BUILD_TYPE=Release \
  -DRAZUM_ENCODER_BOOTSTRAP="$PWD/build/rzc" -DRAZUM_EXPERIMENTAL_LINUX32=ON
cmake --build build/linux32 --target rzc
build/linux32/rzc hello.rz --target linux-armv7l -o hello-arm
```

The example accepts a program like this.

```razum
import stdio

local main() {
    int total = 0
    for i in range(10) { total += i }
    if (total == 45) { print("Ready") }
    return 0
}
```

This build accepts `linux-` followed by one of these CPU names. Variants in a row share a baseline integer instruction set.

| CPU names | Test coverage |
|---|---|
| `armv4l`, `armv5l`, `armv6l`, `armv7l` | ARM state, soft-float EABI. QEMU SA1100, ARM926, ARM1176, Cortex-A9 |
| `i486`, `i586`, `i686` | QEMU 486, Pentium, Pentium II |
| `mips`, `mipsel` | MIPS32 O32, both byte orders on QEMU 4Kc |
| `powerpc`, `powerpc-440fp` | QEMU 750 and 440EP |
| `m68k`, `sh4`, `sparc` | QEMU 68040, SH7750R and MicroSPARC-II |
| `arc700` | Compared with GNU assembler only. Execution is unverified |

The current subset handles `int` locals, addition, subtraction, multiplication, signed branches, loops, recursive calls with by-value integer arguments and printing string literals. Calls use a private stack layout with up to 32 live argument or temporary slots.

### Fixed arrays

A local `int` array has a fixed length. Missing elements start at zero. Constant subscripts use a direct stack offset. A dynamic subscript gets a bounds check unless the optimizer can prove that the loop stays in range.

```rz
checked int score(int bonus) {
    int points[4] = {5, 10, 15}
    int total = 0
    for i in range(points.length) {
        points[i] += bonus
        total += points[i]
    }
    return total
}
```

A failed bounds check exits the experimental program with status 101. Assignments evaluate the value before the index. A failure prevents the memory access, but earlier side effects still happen.

Only static console executables are available. The local frame is limited to 1,008 bytes. Owned arrays, slices, wide integers, floating point, general library calls, C interoperation and native installers still need work. QEMU user-mode tests do not establish a minimum kernel version. The [supported target list](platforms.md) is unchanged.

References include the [ELF program header](https://gabi.xinuos.com/elf/07-pheader.html), the [Arm ELF ABI](https://github.com/ARM-software/abi-aa/blob/main/aaelf32/aaelf32.rst) and [Linux system call conventions](https://man7.org/linux/man-pages/man2/syscall.2.html).
