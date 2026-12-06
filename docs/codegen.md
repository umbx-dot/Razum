# How razum becomes assembly

Rasm is the compiler’s built-in x86-64 encoder for executables, objects and shared libraries. Use `-S` to write the assembly listing alone or `--asm` to keep it alongside the compiled output.

```powershell
.\build\rzc.exe app.rz -S        # writes app.asm, no .exe
.\build\rzc.exe app.rz --asm     # writes app.exe and keeps app.asm
```

## Built-in x86-64 backend

The standard x86-64 build scripts build a local seed from the checked-in encoder object, then use that seed to rebuild the encoder, lexer, and parser from the current Razum sources. The resulting compiler builds the project driver on the host. A cross-build uses the seed to emit the driver for the target. Set `RZ_SEED` to an existing encoder-enabled compiler to use it as the seed. A direct CMake build with no seed links the verified encoder snapshot and uses the C lexer and parser. [Snapshot provenance and refresh](../toolchain/bootstrap/README.md)

Set `RZ_SEED_SHA256` to the expected SHA-256 for an explicit seed executable. The build verifies the hash before invoking the seed. Direct CMake builds can set `RAZUM_ENCODER_BOOTSTRAP_SHA256` with `RAZUM_ENCODER_BOOTSTRAP`. A configured pin persists in that build directory.

```sh
cmake -S . -B build/internal -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DRAZUM_ENCODER_BOOTSTRAP="$(command -v rzc)"
cmake --build build/internal
env PATH= build/internal/rzc examples/hello.rz -O \
    -o build/internal/hello --run
```

Pass the equivalent `-DRAZUM_ENCODER_BOOTSTRAP=C:/path/to/rzc.exe` to the Windows CMake build. The seed builds one native object containing the Razum encoder. The new compiler calls the linked encoder directly. [Encoder entry point](../toolchain/encoder/bridge/native.rz) [Typed lowering](../src/codegen/internal) supplies resolved integer values, registers, and labels. The [shared encoder](../toolchain/encoder/bridge/encode_payload.rz) resolves branches and instruction-relative literal addresses. [ELF writer](../toolchain/encoder/bridge/encode_linux.rz) · [PE writer](../toolchain/encoder/bridge/encode_windows.rz)

Both hosts support a console subset with zero-argument `int` functions, local `int` variables, wrapping addition, subtraction and multiplication, negation, integer comparisons in conditions, and nested `if`, `while` and `for` statements with `break` and `continue`. Calls to supported user functions work in return position. Each function may use up to 128 locals and 32 nested expression spills. Built-in `stdio` string-literal prints write each line immediately and retry short writes. Linux uses `write` and a line feed. Windows uses UTF-16 and `WriteConsoleW` for a console handle, or UTF-8 and `WriteFile` for redirected output. Both Windows paths use CRLF. The compiler prepares both encodings at build time. Windows literals with malformed UTF-8 or more than 8,190 input bytes skip the immediate-output path. [Windows console API](https://learn.microsoft.com/en-us/windows/console/writeconsole)

A second path encodes supported instructions from the existing compiler's function output. It preserves argument passing, call frames, register allocation, scalar arithmetic and control flow. It handles integer operations, indexed arrays, scalar floating-point instructions and the BMI2 shifts emitted for Zen 3. It encodes byte and word unary operations, aligned literal tables, and the packed SSE2 and AVX2 forms used by loop reductions and masked double loops. The Zen 3 forms support 256-bit vectors and 32-byte-aligned constants in executables and libraries. Forward branch sizing includes the maximum padding before those constants. It resolves function-scoped labels and frame constants, then resolves RIP-relative references and initial pointers after code and data placement.

The resulting ELF and PE executables keep writable globals and constant pools in a non-executable data region. The current layout supports emitted scalar, array and struct initializers, zero-filled storage, floating-point and string literals, and pointers initialized to a function or string at the fixed executable load address. [Layout regression and timings](../KNOWLEDGE.md#native-symbols-and-data-layout)

Linux executables align writable data to eight bytes in the file. The loader maps code and data to separate virtual pages and can map the boundary file page twice with distinct permissions. [ELF program loading](https://gabi.xinuos.com/elf/08-pheader.html) · [Executable size measurements](../KNOWLEDGE.md#compact-linux-executables)

Console executables support `int main(string args[])` with compatible runtime code. Linux reads the argument count and vector directly from the entry stack. Windows encodes the bundled command-line parser and imports `GetCommandLineW`, `WideCharToMultiByte` and `VirtualAlloc` to produce UTF-8 arguments. [Argument regression and timings](../KNOWLEDGE.md#native-console-arguments)

The generated path also encodes the bundled buffered standard-output routines for strings, integers and floating-point values, including programs that print runtime arguments. It keeps buffers and runtime globals in writable, non-executable data and flushes pending output before process exit while preserving the return status. The Windows writer emits the linked Kernel32 imports and uses the standard console conversion and redirected-output routines. [Buffered output tests and timings](../KNOWLEDGE.md#native-buffered-output) · [Floating-point output](../KNOWLEDGE.md#native-floating-point-output)

With `--object`, the built-in backend writes x86-64 ELF or COFF relocatable objects for supported programs without external tools. It emits the C ABI header, export symbols, and relocations for RIP-relative data references and initialized pointers. The ELF writer uses the existing System V entry wrappers and marks the stack non-executable. [Object coverage and timings](../KNOWLEDGE.md#native-relocatable-objects)

With `--shared --target linux`, supported libraries build directly as ELF shared objects. The writer emits dynamic symbols, a SysV hash table, the output basename as the SONAME, and relative relocations for initialized pointers. The resulting library supports Linux dynamic loading and can also link into a C program.

The built-in PE writer preserves `program gui;` and the `--gui` and `--console` subsystem overrides for supported builds. With `--dll` or `--shared --target windows`, supported libraries build directly as PE32+ DLLs. The writer emits sorted exports, base relocations, a C ABI header and a module definition file. It forwards process and thread notifications to `DllMain` when defined and preserves the library's attach result. [DLL coverage and timings](../KNOWLEDGE.md#native-windows-dlls)

The built-in backend supports the bundled Linux and Windows heap routines for `new` and `free` in compatible programs. Linux objects and shared libraries keep their heap bookkeeping in writable sections on either backend. Both code paths check array allocation sizes before multiplying by the element size. Compile-time constant counts produce a direct size or `null`. [Allocation coverage and timings](../KNOWLEDGE.md#native-heap-allocation)

Supported Windows executables and DLLs can call name-based imports from multiple libraries or use a Kernel32 table that exceeds the compact layout. The encoder groups thunks by DLL, places the import section after code and data, and maps the first section immediately after the page-rounded PE headers. It resolves RIP-relative calls and function pointer loads after placing the tables. [Windows import coverage](../KNOWLEDGE.md#native-windows-import-tables)

The built-in backend recognizes supported instruction forms in bundled inline code, including Linux system-call wrappers and the math library. Bundled text functions and the file and JSON code that calls them can also use the built-in backend. Linux executables initialize environment lookup from the initial process stack. Exported ELF libraries still require a standalone entry point to use that environment API. Linux AES-GCM uses the built-in encoder for CPU feature detection, AES rounds, byte shuffles and carry-less multiplication. The built-in encoder also handles byte arithmetic and repeated buffer fills and copies used by DNS, signature verification, and offscreen graphics. Bundled atomics, channels and threaded output use the built-in encoder on both platforms. Linux encodes its thread startup routine, and Windows resolves its thread and synchronization imports. The built-in encoder handles the HTTP and HTTPS server on both targets, including the Linux signal trampoline and packed header scanning. Native executables can include the Linux HTTPS client helper or their host’s archive helper directly as binary data. Source-level inline assembly and imported assembly units can use the built-in encoder for supported instructions. [User assembly coverage](#user-assembly) [Bundled adapter coverage](../KNOWLEDGE.md#native-bundled-adapters)

Built-in executables support bundled line and numeric input on both platforms. Supported Linux shared libraries and Windows DLLs can use the same readers. A zero-capacity foreign buffer leaves the stream and buffer untouched. [Input coverage and timings](../KNOWLEDGE.md#native-standard-input)

Rasm is the artifact writer for every target. Unsupported assembly forms produce a build error before the prior artifact is replaced. `-S` emits a NASM-compatible listing, and `--asm` keeps the listing beside a successful Rasm build. [Shared-library coverage and timings](../KNOWLEDGE.md#native-linux-shared-libraries)

`-O` uses tail jumps for direct returns and elides jumps to the next laid-out function. Windows PE uses separate writable import data and executable code sections. [Measured timings and sizes](../KNOWLEDGE.md#integer-control-flow-and-standalone-coverage)

Run the standalone audit on the host being tested. It builds each case normally and again with external tools unavailable. It covers executables, objects and shared libraries in plain, `-O` and Zen 3 modes. Pass `--require` to fail on any external tool dependency and `--verbose` to list the affected cases.

```sh
python3 -B tests/encoder/test_parity.py build/rzc --require
```

On Windows, use `python` and the path to `rzc.exe`.

## User assembly

The built-in encoder accepts a subset of `asm { }` and imported `.asm` units. The subset includes register moves and sign or zero extension, supported memory and frame-slot operands, address calculation, scalar integer arithmetic and bitwise operations, shifts and rotates, comparisons and conditional moves, stack-register operations, supported SSE, AVX and x87 forms, MXCSR loads and stores, calls, jumps and stack-cleanup returns such as `ret 32`. Imported units can define `rz@` entry labels on their own lines. Mnemonics, register names and operand qualifiers are case-insensitive. Labels and macro names are case-sensitive.

64-bit effective addresses can use an index without a base, as in `[r12 * 8 - 7]`, or a literal displacement, as in `[abs 4096]`. The encoder also accepts the scaled index before the base. Use `nosplit` to request the index-only form for expressions such as `[nosplit rax * 2]`. Place `byte` or `dword` inside the brackets to force the displacement width, as in `[byte rax]` or `[dword rax + 8]`. Base-free and RIP-relative addresses use a four-byte displacement.

Use 32-bit registers in an address such as `[r10d + r12d * 4 + 8]` to select 32-bit address arithmetic. The encoder emits the address-size prefix and the CPU zero-extends the result. A base and index must have the same register width.

`push` and `pop` accept 16-bit and 64-bit registers and memory operands. A memory operand without a size uses 64 bits. `push` also accepts constant immediates and selects the short encoding when the value fits. `push strict word 1` writes a 16-bit immediate, and `push strict qword 1` writes a sign-extended 32-bit immediate.

The implicit-operand string families include `movs`, `stos`, `lods`, `cmps`, `scas`, `ins` and `outs`. Choose the available width with the mnemonic suffix, as in `movsq` or `scasw`. The built-in encoder accepts `rep`, `repe`, `repz`, `repne` and `repnz` prefixes for these forms.

The built-in encoder handles `xchg`, `xadd` and `cmpxchg` with 8-, 16-, 32- and 64-bit operands. Memory forms accept `lock`, and the encoder also supports `lock inc`, `lock dec`, `lock neg` and `lock not` on sized memory. Use `cmpxchg8b` and `cmpxchg16b` for paired compare-and-exchange on memory. `add`, `adc`, `sub`, `sbb`, `and`, `or` and `xor` accept `lock` when the destination is memory and the other operand is a register or immediate.

`bt`, `bts`, `btr` and `btc` accept 16-, 32- and 64-bit destinations and a register or immediate bit index. The modifying forms accept `lock` with a memory destination, as in `lock btr qword [rel rz@flags], 63`.

Conditional moves such as `cmovz` accept 16-, 32- and 64-bit register destinations. The source can be a register or memory. A condition-byte instruction such as `setz` can write to a byte register or memory. Byte operands include `ah`, `ch`, `dh`, `bh`, `spl`, `bpl`, `sil` and `dil`. The four high-byte registers require an instruction without a REX prefix. For example, `movzx eax, ah` is valid. `movzx rax, ah` requires REX and is rejected. [Intel register operands](https://cdrdv2-public.intel.com/843827/253665-sdm-vol-1-dec-24.pdf#page=83)

The BMI2 instructions `pdep`, `pext`, `bzhi`, `mulx`, `rorx`, `shlx`, `shrx` and `sarx` accept 32- and 64-bit operands, including memory sources. They require CPU support for BMI2. [Intel BMI2 instructions](https://cdrdv2-public.intel.com/851056/253665-087-sdm-vol-1.pdf#page=124)

`crc32` accumulates a CRC-32C checksum from a byte, word, dword or qword source. An unsized memory operand selects a byte. Use an explicit `word`, `dword` or `qword` to select a wider load. The instruction requires SSE4.2 support. [Intel CRC32 reference](https://cdrdv2-public.intel.com/874240/325462-090-sdm-vol-1-2abcd-3abcd-4.pdf#page=905)

`rdtscp` reads the time-stamp counter into `edx:eax` and the processor auxiliary value into `ecx` on supported CPUs. `lfence`, `mfence` and `sfence` encode their x86 memory barriers. [Intel RDTSCP reference](https://cdrdv2-public.intel.com/671200/325462-sdm-vol-1-2abcd-3abcd.pdf#page=1778)

`bswap` reverses the bytes of a 32- or 64-bit register. The word forms `bswap ax`, `bswap cx`, `bswap dx` and `bswap bx` exchange the high and low bytes. `movbe` reverses bytes while copying between memory and a 16-, 32- or 64-bit register. It requires CPU support for MOVBE. [Intel MOVBE reference](https://www.intel.com/content/dam/www/public/us/en/documents/manuals/64-ia-32-architectures-software-developer-vol-2b-manual.pdf#page=55)

x87 assembly supports `st0` through `st7`, stack arithmetic and comparisons, and memory forms such as `fld dword [rax]`, `fstp qword [rax]` and `fld tword [rax]`. `tword` denotes an 80-bit operand. Use `fnclex` or `fclex` to clear x87 exceptions. `fclex`, `finit`, `fstcw` and `fstsw` include a wait for pending exceptions. [Intel x87 instruction reference](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)

`movsx`, `movzx` and `lea` accept 16-, 32- and 64-bit register destinations. The destination determines the result width. An explicit size on the memory operand of `lea` leaves the address calculation unchanged.

Inline and imported assembly support `%define NAME VALUE`, empty flag definitions with `%define NAME`, and `%undef NAME`. Directive keywords are case-insensitive. Macro names defined by `%define` and `%macro` are case-sensitive. Use `%idefine`, `%ixdefine` or `%iassign` for a case-insensitive single-line macro name. Formal parameters keep their exact spelling. When definitions overlap, the most recent matching definition takes precedence for its arity. Object-style values can reference registers, other macros and constant expressions. References in the replacement are resolved when the macro is used. For parameterized macros, put the opening parenthesis immediately after the name in the definition, as in `%define ADD(a, b) ((a) + (b))`. The built-in preprocessor supports up to 16 parameters per macro, nested calls and overloads that take different numbers of arguments. A single-line macro can expand to an entire instruction. Call it at the start of the line, as in `LOAD(eax, [rsp + 8])`. Inline definitions can span blocks in emitted function order. Definitions stay active across later linked assembly units until `%undef` removes them or assembly ends. Rasm rejects macro names that would also expand in separately emitted runtime assembly. Assembly listings preserve the original directives. [NASM single-line macros](https://www.nasm.us/doc/nasm05.html#section-5.3)

Use `%xdefine NAME VALUE` or `%xdefine NAME(arg) VALUE` to expand macro references at definition time. A later definition leaves captured references unchanged. Formal parameters receive their values when the macro is called. An explicit `%+` paste in the captured replacement uses the written spelling of an adjacent formal name.

Use `%defstr NAME tokens` to expand a sequence of tokens and store the result as a quoted string. For example, `%defstr LINE mov eax, 42` lets `db LINE` emit the text `mov eax, 42`. Use `%idefstr` for a case-insensitive name. Whitespace between tokens is normalized, and whitespace within quoted tokens is preserved. Use `%deftok NAME quoted_string` to define a macro from the decoded tokens in a quoted string. Those tokens expand when the macro is used. `%ideftok` defines a case-insensitive name. [NASM token definitions](https://www.nasm.us/doc/nasm05.html#section-5.3.10)

Use `%defalias NAME TARGET` to redirect a macro name. Definitions and `%undef` through the alias act on the target. `%idefalias` accepts the alias name without case sensitivity. `%ifdefalias` tests whether the alias exists, even when its target is undefined. `%undefalias NAME` removes the alias, and `%clear defalias` removes all aliases. Use `%aliases off` and `%aliases on` to suspend and resume alias lookup. [NASM macro aliases](https://www.nasm.us/doc/nasm05.html#section-5.3.11)

Define a fixed-arity multiline macro with `%macro NAME N` and `%endmacro`. Use `%1` through `%N` for its arguments and `%0` for the argument count. Invoke it as `NAME arg1, arg2` and use `%unmacro NAME N` to remove that arity. Define case-insensitive calls with `%imacro`, and remove that definition with `%unimacro`. When arity ranges overlap, the newest matching definition takes precedence. The built-in encoder supports nested calls up to 16 levels. Use a label such as `%%done:` inside a macro body to give each expansion its own branch target. Use an argument range such as `1-3` or `1-*`, and put `+` after a count or finite range to fold extra operands into the final parameter. The native preprocessor accepts up to 16 supplied arguments. List default operands after the arity, as in `%macro NAME 1-3 10, 20`. Macro references in defaults are evaluated at definition time. Macro bodies can use the same conditional directives and can test positional arguments. Use `%rep count` and `%endrep` to repeat lines. Use `%exitrep` inside the block to stop the innermost repetition. Inside a macro, `%rotate N` rotates arguments left for positive counts and right for negative counts. Use `%{1}` next to another token to construct a name. Use an inclusive range such as `%{1:3}` or `%{3:1}` to emit a comma-separated argument list. Use the `%+` operator to join tokens explicitly. The preprocessor expands the operands before joining them and checks the result for further macro substitutions.

Use `%ifdef` to test whether any of the listed single-line macro names exists, or `%ifndef` to test whether they are all absent. Separate names with spaces. Use `%elifdef` or `%elifndef` for another test, and `%else` and `%endif` to finish the branch. Use `%ifmacro` to test for a multiline macro with its original definition spelling and an optional arity or range. Use `%ifidn` or `%ifidni` to compare tokens with or without ASCII case sensitivity. The corresponding negated and `%elif` forms are available. Conditions can nest. Inactive branches contribute neither symbol references nor include dependencies. Each included file closes its own conditional blocks. [NASM conditional assembly](https://www.nasm.us/doc/nasm05.html#section-5.7)

`%ifid`, `%ifnum` and `%ifstr` test the first expanded token for an identifier, integer, or string. `%ifnum` skips leading signs. Use `%iftoken` to test for exactly one token or `%ifempty` to test for an empty expansion. These tests also support negated and `%elif` forms. [NASM token tests](https://www.nasm.us/doc/nasm05.html#section-5.7.7)

`%push NAME` opens a named preprocessor context. `%repl NAME` renames the current context, and `%pop NAME` closes it after checking the name. `%ifctx` tests the top context against one or more names. Context names are case-insensitive. [NASM context stack](https://www.nasm.us/doc/nasm05.html#section-5.10)

Use `%$label:` to define a label in the current context and `%$label` to reference it. Use `%$$label` to reference a label one context outward. Different contexts can reuse the same label spelling. To scope a single-line macro to the current context, define `%$NAME` with `%define`, `%assign` or `%xdefine`. Use an extra dollar sign per enclosing context when accessing a definition from an inner scope. `%undef` removes a selected definition, and `%pop` discards definitions in the closed context. A context reference inside a `%define` replacement is resolved in the context active when the macro expands. `%xdefine` and multiline defaults capture any currently defined context references. Undefined references are resolved when the replacement expands.

`%assign` evaluates an integer expression when it defines a macro. `%if` and `%elif` test integer expressions for a nonzero result. Immediate operands and integer data directives also accept constant expressions. Supported operators include arithmetic, bitwise operations, shifts, comparisons, and Boolean operations. Expressions can use parentheses. Use a space after the remainder operators before a number so NASM reads it as an operand. [NASM expressions](https://www.nasm.us/doc/nasm03.html#section-3.5)

Use `%strlen NAME "text"` to store the decoded byte length and `%strcat NAME "one", "two"` to concatenate strings. Use `%substr NAME "abcd" 2, 2` to store `"bc"`. The start position is one-based. A start below one selects the beginning, and a start past the end produces an empty string. Omit the length to select one byte. A length of `-1` selects through the end, and `-2` leaves out the last byte. The `%istrlen`, `%istrcat` and `%isubstr` forms make the resulting macro name case-insensitive. [NASM string directives](https://www.nasm.us/doc/nasm05.html#section-5.4)

Inline and imported assembly can use `%include "path.inc"` or single quotes to insert assembly from a file. Relative paths, including nested paths, are resolved from the compiler's working directory. For `rz build`, that directory is the project root. To include a header once, wrap it in `%ifndef HEADER_INCLUDED` and `%endif` and place `%define HEADER_INCLUDED` before its contents. The guard and any other definitions in active branches remain visible to later linked assembly units. The imported `.asm` file declares its own `rz@` entry labels. Its included fragments can use local labels and call other assembly entries. Included files are recorded as target inputs. Assembly listings keep the original include directive. [NASM include syntax](https://www.nasm.us/doc/nasm05.html#section-5.9.1)

Use `incbin "path.bin"` to copy a binary file into code or an initialized section. Optional offset and count expressions select a range, as in `incbin "table.bin", 16, 32`. A label can precede the directive on the same line, including a macro-local label inside a macro. The built-in encoder reads the file from the same working directory as `%include`, clamps the slice at the file end, and tracks it as a build input.

`db`, `dw`, `dd` and `dq` accept quoted strings. Each `dw`, `dd` or `dq` string is padded independently to a multiple of its two-, four- or eight-byte width. For example, `dw "abc", "d"` emits the bytes for `abc`, a zero byte, then the byte for `d` and a zero byte.

Single and double quotes preserve their contents as bytes. Backticks accept escapes for control characters, hexadecimal and octal bytes, and Unicode code points. They also accept the NASM 3.02 braced and decimal forms. [NASM string escapes](https://www.nasm.us/doc/nasm03.html#section-3.4.2)

An integer expression can use a character constant of one to eight bytes, packed in little-endian order. For example, `mov eax, "AB"` loads `0x4241`. Token comparisons such as `%ifidn` compare the decoded bytes of quoted strings.

Macro replacements, call arguments and default arguments can contain quoted strings, including commas and semicolons. Use `%define HEADER "config.inc"` with `%include HEADER`, or supply a macro such as `TABLE_PATH` as the first operand of `incbin TABLE_PATH, 16, 32`.

Inside a multiline macro, `%include %1` loads the file named by the first argument when the macro is invoked and that branch is active. The included file can define macros for subsequent lines and can include other files. Both `%include` and `incbin` accept backtick filenames and decode their escapes before opening the file.

Integer literals accept signed decimal, hexadecimal, octal and binary forms. Use standard prefixes such as `0x`, `0o` and `0b`, or NASM suffixes such as `h`, `q` and `b`. Digits may be grouped with underscores. NASM's deprecated dollar-prefixed hexadecimal form is also accepted when the first digit after the dollar sign is numeric. [NASM numeric constants](https://www.nasm.us/doc/nasm03.html#section-3.4.1)

Inline and imported assembly accept `db`, `dw`, `dd` and `dq` with comma-separated integer expressions. These directives emit 1, 2, 4 and 8 little-endian bytes per operand. Use `times (2 + 1) db 0x43, 0x28` to repeat the whole value list. The `db` directive also accepts single-quoted or double-quoted byte strings and backtick strings with escapes. Semicolons and commas inside a string are part of its contents. Use `align N, db 0` to align code, writable data or read-only data to a power of two through 4096 bytes.

An imported assembly unit can switch between executable code with `section .text` and writable initialized data with `section .data`. `segment` is an alias for `section`. Place a new `rz@` entry label before the first instruction after switching back to code, and finish the unit in `.text`. Imported units can also reserve writable, initially zero storage in `section .bss` with `resb`, `resw`, `resd` or `resq` and a constant count. Use `alignb N` to align the next reservation to a power of two through 4096 bytes. The loader reserves this space without storing zero bytes in the file. ELF and COFF objects retain the section and its relocations for the linker. Put read-only integer tables in `section .rodata` or `section .rdata`. The native encoder uses readable, non-executable mappings in executables and shared libraries. Objects preserve the read-only section and its relocations for linking. Append `align=N` to any of these section declarations to raise the section alignment. Use a decimal power of two through 4096. Reopening the section retains the largest requested alignment. Use `align` or `alignb` when you need padding at the current position. Standard section declarations also accept qualifiers that match their type and permissions. For example, `.text` accepts `code` or `progbits alloc exec nowrite`, and `.bss` accepts `bss` or `nobits alloc noexec write`. With `--target linux --object`, named `PROGBITS` sections such as `.text.hot` or `.data.counter` retain their names, flags and alignment in the ELF object. Use `alloc` or `noalloc`, `exec` or `noexec`, and `write` or `nowrite` to set the section permissions. Reopening an existing section keeps its flags and may raise its alignment. Calls, jumps, RIP-relative references and initialized pointers between sections carry relocations for the linker. With `--target windows --object`, named sections such as `.text$hot` use COFF section names and relocation records. Use `code`, `data` or `rdata` to select the section characteristics and `align=N` for a power of two through 8192. The writer stores names longer than eight bytes in the COFF string table. Custom zero-fill sections, TLS sections, COMDATs, and custom sections in executables and shared libraries are outside the current Rasm assembly syntax. [NASM COFF section attributes](https://www.nasm.us/doc/nasm09.html#section-9.6.1) [NASM section alignment](https://www.nasm.us/doc/nasm09.html#section-9.1.2) [Coverage](../KNOWLEDGE.md#native-user-assembly)

Local labels such as `.again:` can be followed by an instruction on the same line. In inline assembly, each containing Razum function has its own local label scope. In an imported assembly unit, the scope begins with each `rz@` entry label. A label in an explicit data section can share a line with an initialized literal or storage reservation. Direct `jmp` and conditional jumps resolve forward and backward references within the scope. Use `short` or `near` to select the displacement width. An explicit short branch must fit in a signed byte. Indirect `jmp` accepts a 64-bit register or memory operand. [NASM local label syntax](https://www.nasm.us/doc/nasm03.html#section-3.9)

With `--target linux --object`, declare an external function in an imported assembly unit with `extern function_name`. Use `call function_name wrt ..plt`, `jmp function_name wrt ..plt` or a near conditional jump with the same suffix. The linker resolves the branch through the procedure linkage table when the function lives in another shared library. A bare external branch uses a direct PC-relative relocation in either ELF or COFF `--object` output. COFF uses `IMAGE_REL_AMD64_REL32` against the unresolved symbol. [NASM ELF relocations](https://www.nasm.us/doc/nasm09.html#section-9.10.3)

`loop`, `loope` or `loopz`, `loopne` or `loopnz`, `jrcxz` and `jecxz` accept a label or `$` for the current instruction. They use a signed-byte displacement. The `a32` prefix selects `ecx` for the loop instructions in 64-bit code.

Use `times (2 + 1) nop` to repeat one instruction. The count is a nonnegative integer expression. A zero count emits no bytes and still validates the instruction's operands.

## Cross-compilation

`rzc --target windows` selects PE executables and DLLs or COFF objects. `rzc --target linux` selects ELF executables, objects or shared libraries. Both use the selected platform's bundled source and entry code. The built-in encoder emits supported executables and objects in either direction and supported Linux shared libraries from both hosts without external build tools. Assembly listings follow the same target selection. `--run` requires the host target. After moving a Linux executable built on Windows to Linux, set its executable bit with `chmod +x`.

A compiler with `--target` support can build the encoder and project manifest reader objects for a different CMake target. Set `RAZUM_ENCODER_BOOTSTRAP` to the host `rzc`, set `RAZUM_ENCODER_BOOTSTRAP_TARGET` to the destination system, and configure CMake with that system's x86-64 C toolchain. On Windows, the legacy Linux shared-library path needs a Linux cross compiler in `RZ_CC`. [Project builds](projects.md#cross-compilation) · [Verification](../KNOWLEDGE.md#cross-target-builds)

To cross-build programs that use archive support, build the `razum-archive-backend` target for the program's OS. Configure the compiler build with `-DRAZUM_FOREIGN_ARCHIVE_BACKEND=/full/path/to/razum-archive-backend` or the Windows `.exe`. To compile Linux HTTPS clients with a Windows compiler, build `razum-https-backend` on Linux with libcurl development files available and configure the Windows compiler build with `-DRAZUM_LINUX_HTTPS_BACKEND=/full/path/to/razum-https-backend`.

CMake checks the x86-64 executable format and embeds the supplied helpers in `rzc`. Programs that use a helper embed its bytes and use the destination OS's runtime libraries. If a cross-build requires a helper that was omitted, `rzc` reports which payload is missing. Run `tests/encoder/test_cross_payloads.py` with the compiler path, foreign archive helper path and, on Windows, the optional Linux HTTPS helper path to verify the embedded bytes on both encoding paths.

## File layout

| Part | Contents |
|---|---|
| Header | `bits 64`, `default rel`, `org 0`, then the DOS header, PE header, optional header and one section header, each field commented |
| `rz@entry` | Program entry: reserve shadow space, `call $main`, `call rz@flush` if the program links buffered output, pass `main`'s result to `ExitProcess` |
| Functions | Every razum function the program calls (directly or through other functions), including library functions, in load order. Unused ones are left out |
| Linked units | `; from <file>` and the text of each `.asm` unit whose `rz@` labels are referenced |
| Data | Floating constants (`num@N`), globals (`$name`), strings (`str@N`) |
| Imports | One import address table per DLL (`pe@iat@dll`, entries `iat@Name` or `iat@dll@Name`), the import directory with one entry per DLL, function names, DLL names |
| `pe@image_end` | End of the file |

There is one section that is readable, writable and executable, aligned to 4 bytes, so every file offset equals its address offset in memory. `default rel` makes memory accesses relative to the instruction (RIP-relative).

## Names in the output

| Name | Means |
|---|---|
| `$name` | Your function or global `name`. `$` lets NASM accept any name, including `add` or `rcx` |
| `.name` | Your local variable or parameter, as an offset from `rsp` |
| `.name@1`, `.name@2` | A later variable with the same name in another block |
| `.@frame` | Size of the current function's stack frame |
| `.@t0`, `.@t1` | Temporary slots for intermediate results |
| `.@else3`, `.@while5`, `.@large7`, ... | Jump targets made by the compiler |
| `rz@name` | Assembly routines from libraries or your modules |
| `iat@Name`, `iat@dll@Name` | The address of the imported function `Name` from `kernel32.dll` or from `dll.dll`; a call to an `extern` function is `call [iat@dll@Name]` |
| `str@N`, `num@N`, `pe@...` | Strings, floating constants, PE structure |

razum names cannot contain `@`, so compiler names never collide with yours.

## Functions and the stack frame

Every function follows the Windows x64 calling convention:

- Arguments 1-4 arrive in `rcx`, `rdx`, `r8`, `r9`, or `xmm0`-`xmm3` for `float` and `double`; further arguments are on the stack.
- The result is returned in `rax` (integers, `bool`, `char`, `string`) or `xmm0` (`double`, and `float` in single precision).
- The caller reserves 32 bytes of "shadow space" above its stack arguments, and `rsp` must be 16-byte aligned at every `call`.

```nasm
; int square(int value)
$square:
.@frame equ 40
.value equ 48
    mov qword [rsp + 8], rcx      ; store argument 1 in its home slot
    sub rsp, .@frame
    ; 8: return value * value;
    mov rax, qword [rsp + .value]
    imul rax, qword [rsp + .value]
    movsxd rax, eax               ; int result: keep the low 32 bits, sign-extended
    add rsp, .@frame
    ret
```

Frame layout after `sub rsp, .@frame`, from `rsp` upwards:

| Offset | Contents |
|---|---|
| 0 | 32 bytes shadow space for the calls this function makes |
| 32 | Stack arguments for the widest call this function makes (arguments 5 and up) |
| then | One 8-byte slot per local variable (`.name equ offset`) |
| then | One 8-byte slot per temporary (`.@tN equ offset`) |
| `.@frame` | The return address; `.@frame` is chosen so `rsp` stays 16-byte aligned |
| `.@frame + 8` | Home slots of arguments 1-4, then the caller's stack arguments 5+ |

Each argument is copied from its register to its home slot at entry, so parameters are read exactly like locals. Generated code uses only `rax`, `rcx`, `rdx`, `r8`, `r9` and `xmm0`-`xmm3`, which every call may change anyway, so no register needs saving.

## Types in memory and registers

Every variable has one 8-byte slot, whatever its type.

| Type | Slot holds | Computed in |
|---|---|---|
| `bool`, `char`, `byte`, `ushort`, `uint` | the value zero-extended to 64 bits | `rax` |
| `sbyte`, `short`, `int` | the value sign-extended to 64 bits | `rax` |
| `long`, `ulong` | the value | `rax` |
| `string` | the address of the text | `rax` |
| `float` | the float in the low 4 bytes | `xmm0`, as a double |
| `double` | the value | `xmm0` |

Because every integer slot holds the exact value in 64 bits, ordinary 64-bit instructions give the right answer for every type up to 32 bits, signed or unsigned. One extend instruction after an operation brings a result back to its type:

| Result type | Instruction |
|---|---|
| `int` | `movsxd rax, eax` |
| `uint` | `mov eax, eax` |
| `short` / `ushort` | `movsx rax, ax` / `movzx eax, ax` |
| `sbyte` / `byte`, `char`, `bool` | `movsx rax, al` / `movzx eax, al` |

It appears after `+ - * / %`, unary `-`, narrowing casts, compound assignments and `++`/`--` on narrow variables, and after calls that return narrow types. `long` and `ulong` need none. Only `ulong` needs unsigned instructions: `div` instead of `idiv`, and `jb`/`ja`-style jumps instead of `jl`/`jg`.

## Arrays and structs in memory

Arrays and structs are stored packed, at their real sizes: an `int` element takes 4 bytes, a `byte` 1, as in C. A local array or struct takes its size rounded up to 8 bytes in the frame; a global one is written into the data with `times N db 0` for zeros, so a large global array makes the `.exe` larger by its size.

| razum | Assembly |
|---|---|
| `numbers[1] = 7;` | `mov dword [rsp + .numbers + 4], 7` |
| `numbers[1] += 3;` | `add dword [rsp + .numbers + 4], 3` |
| `p.flag++;` (byte field at offset 8) | `inc byte [rsp + .p + 8]` |
| `x = p.second;` | `movsxd rax, dword [rsp + .p + 4]` ... |
| `numbers[i] = v;` | value into a temporary, `mov rcx, i` / `lea rax, [rsp + .numbers]` / `lea rax, [rax + rcx*4]`, `mov dword [rax], ecx` |
| `a = b;` (24 bytes) | `lea rcx, [rsp + .b]` and three `mov rdx, qword [rcx + k]` / `mov qword [rax + k], rdx` pairs; above 128 bytes a loop |

- A place whose address is known when compiling (a local or global, with constant indexes and fields) is used directly as the memory operand. Otherwise its address is computed into `rax`.
- Because elements are stored at their real size, `+=`, `-=`, `++` and `--` act on memory directly (`add dword [...]`) and wrap at the element's size. `*=`, `/=` and `%=` load, compute and store.
- A declared array or struct is zeroed first (`mov qword [...], 0` for up to 128 bytes, a loop above), then its `{ }` list or text is stored.
- An array or struct argument passes its address. An array parameter also takes the next argument position for its length, so `long sum(int values[])` receives the address in `rcx` and the length in `rdx`.
- A frame larger than 4096 bytes is reserved one page at a time (`.@probe:` loop), because Windows grows the stack only through the guard page just below it. The stack is 8 MiB.

## Pointers and the heap

A pointer is an 8-byte value in `rax` like a `long`. `*p`, `p[i]` and `p.field` load the pointer and then use the same sized loads and stores as array elements (`movsxd rax, dword [rax]`, `mov dword [rax], ecx`). `&x` is `lea rax, [rsp + .x]`.

A narrow integer variable (`int`, `short`, `byte`, ...) whose address is taken anywhere is accessed with sized instructions too (`movsxd rax, dword [rsp + .x]`, `add dword [rsp + .x], 1`), because a write through the pointer changes only its low bytes and the 64-bit slot would no longer hold the extended value.

`new` calls `rz@allocate` (`HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size)`), `free` calls `rz@release` (`HeapFree`); both come from `libraries/program/assembly/` and are linked only when used.

## Statements

| razum | Assembly |
|---|---|
| `long x;` | `mov qword [rsp + .x], 0` |
| `x = 5;` | `mov qword [rsp + .x], 5` |
| `x = a + b;` (longs) | `mov rax, qword [rsp + .a]` / `add rax, qword [rsp + .b]` / `mov qword [rsp + .x], rax` |
| `x++;` (long) | `inc qword [rsp + .x]` |
| `x += 5;` (long) | `add qword [rsp + .x], 5` |
| `b += 10;` (byte) | `mov rax, qword [rsp + .b]` / `add rax, 10` / `movzx eax, al` / `mov qword [rsp + .b], rax` |
| `f = 0.5;` (float) | `movsd xmm0, qword [num@1]` / `cvtsd2ss xmm0, xmm0` / `movss dword [rsp + .f], xmm0` |
| `return e;` | value into `rax`/`xmm0`, `add rsp, .@frame`, `ret` |

`if (a < 10) A else B`:

```nasm
    mov rax, qword [rsp + .a]
    cmp rax, 10
    jge .@else2          ; jump when the condition is false
    ...A...
    jmp .@endif1
.@else2:
    ...B...
.@endif1:
```

`while (c) S` tests at the top and jumps back from the bottom. `for (init; c; step) S` is `init`, then the same loop with `step` at its own label, so `continue` jumps to the step and `break` jumps past the loop.

## Expressions

The result of an integer, `bool` or `string` expression ends up in `rax`; of a `float` or `double` expression, in `xmm0` as a double.

- If the right side of an operator is a variable or a literal that fits in 32 bits, it is used directly as the instruction's operand: `add rax, qword [rsp + .b]`, `cmp rax, 10`.
- Otherwise the left side is saved in a temporary, the right side is computed, and both are brought back together: `mov .@t0, rax` ... `mov rcx, rax` / `mov rax, .@t0` / `add rax, rcx`.
- `/` and `%` use `cqo` and `idiv rcx` (`xor edx, edx` and `div rcx` for `ulong`); `%` takes the remainder from `rdx`.
- Comparisons used as values become `cmp`, `setCC al`, `movzx eax, al`. Inside conditions they become `cmp` and one conditional jump, and `&&`/`||` become chains of jumps that skip the right side.
- Floating comparisons use `ucomisd`, with an extra `jp` for `==` and `!=` so NaN compares correctly.
- Floating negation flips the sign bit with `btc`.

| Conversion | Instructions |
|---|---|
| integer to double | `cvtsi2sd xmm0, rax` |
| `ulong` to double | the same when the top bit is clear; otherwise halve (keeping the low bit), convert and double |
| double to integer | `cvttsd2si rax, xmm0`, then the extend instruction of the target |
| double to `ulong` | the same below 2^63; otherwise subtract 2^63, convert and set the top bit |
| `float` variable to double | `cvtss2sd xmm0, dword [rsp + .f]` |
| double to `float` | `cvtsd2ss xmm0, xmm0` |
| integer to `bool` | `test rax, rax` / `setne al` / `movzx eax, al` |

## Calls

All arguments are computed first, the complicated ones into temporaries. Then stack arguments are stored at `[rsp + 32]`, `[rsp + 40]`, ..., registers are loaded, and `call $name` follows. Loading registers last means computing one argument can never overwrite another. A `float` argument is passed in single precision, as the convention requires.

## asm blocks

The text of an `asm { }` block is copied into the function unchanged, with the common indentation removed. Lines that are labels (`.done:`) start at column 0; every other line is indented by four spaces. The source comment `; N: asm {` marks where it starts.

## DLLs

With `--dll` the same file layout is used with these differences:

| Part | Executable | DLL |
|---|---|---|
| Preferred base (`pe@base`) | `0x140000000` | `0x180000000` |
| File characteristics | `0x0022` | `0x2022` (adds "DLL") |
| DLL characteristics | `0` | `0x0060`: relocatable with high-entropy addresses, so Windows usually loads it elsewhere |
| Entry `rz@entry` | calls `main` and `ExitProcess` | Forwards the Windows arguments to `DllMain` when defined. Preserves its process attach return value and flushes buffered output on process detach. Without a hook it returns 1. |
| Export directory | empty | `pe@exports`: sorted names, ordinals and the `$name` addresses of exported functions and mutable globals |
| Relocation directory | empty | one block per absolute address: each string pointer in data is `pe@reloc@N: dq pe@base + str@M`, and Windows adds the load offset to it |

An exported function stores its narrow integer and `bool` parameters again after the usual home-slot spill (`movsxd rax, dword [rsp + 8]` / `mov qword [rsp + 8], rax`), because C callers leave the upper register bits undefined while razum code expects every slot extended to 64 bits.

## Linking library code

There is no linker. `rzc` builds the program text, then:

1. Collects every `rz@name` the text references.
2. Finds the `.asm` unit that defines each label (`rz@name:` or `rz@name equ` at the start of a line), among the library units embedded in `rzc` and the `.asm` files of imported folders.
3. Adds that unit and repeats with the labels the unit references, so dependencies come along.
4. Collects every `iat@Name` and `iat@dll@Name` in the program and the added units, groups them by DLL, and builds one import descriptor per DLL. `ExitProcess` is always imported.

Globals declared in library files (constants such as `MB_OK` or `PI`) are emitted only when the program uses them.

A program that prints a string therefore contains `rz@write_string`, `rz@write_newline`, `rz@write`, `rz@flush`, `rz@write_handle` and the buffer variables, and imports `ExitProcess`, `GetStdHandle`, `GetConsoleMode`, `VirtualAlloc` and `WriteFile`. A program that prints nothing imports only `ExitProcess`.
