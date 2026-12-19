# Razum source layout

| Path | Purpose |
|---|---|
| `compiler/rzc/` | Compiler entry point, frontend, checker, optimizer, and lowering |
| `compiler/rz/` | Project manifests, packages, target scheduling, and build state |
| `compiler/rasm/` | x86-64 and AArch64 instruction encoding and native file formats |
| `libraries/` | Standard library, including the native archive and HTTPS helpers |
| `installer/` | Windows and Linux installers |
| `editors/vscode/` | VS Code syntax highlighting, diagnostics, and run commands |
| `docs/`, `website/` | Reference, Learn, and Playground |

## Compile a source file

`rzc` loads the source and imports, then tokenizes and parses them. The Razum frontend is under `compiler/rzc/frontend/`. Its parser builds indexed syntax nodes, which the C checker reads through an adapter.

The checker resolves names, types, and lifetimes. After lowering and any requested optimization, Rasm encodes the instructions and writes the native file.

The ARM64 preview shares the checked syntax tree, control-flow lowering, and ELF writers. Its lowering uses the language's storage widths, passes slices as address and length pairs, and returns owned records into caller-provided storage. Scalar calls use separate integer and floating-point register banks and aligned stack slots. Bounds checks and the checker's ownership cleanup lists lower to native instructions. Rasm encodes AArch64 instructions and the Linux I/O and heap routines in `compiler/rasm/arm64/`. It writes executable globals into a writable ELF segment separate from code. The project driver keys build output and receipts by OS and CPU. Its Linux `rz_system/` modules use the shared Linux ABI for directory-relative paths, process launch, and descriptor handling. The target-specific driver modules select the native architecture for the default build.

`libraries/stdio/internal/arm64/` implements decimal input, decimal output, and text formatting in Razum for ARM64 and RISC-V. `libraries/stdio/internal/arm64_sync/` shares the standard futex mutex to keep ARM64 console writes intact across threads. `libraries/text/internal/arm64/` shares the decimal routines and supplies native text operations for both targets. `compiler/rzc/driver/load_linux_runtime.c` checks the modules separately from user sources. Lowering emits only the referenced routines.

`compiler/rzc/codegen/internal/internal_arm64_helper_leaf.c` exposes the target's embedded archive and HTTPS executables as byte ranges. CMake validates foreign helper binaries before embedding them.

`compiler/rzc/codegen/index_range_covers.c` applies the shared counted-loop proof to an array access. ARM64 lowering uses the result to form the address without reloading the length or spilling the index.

`compiler/rzc/bootstrap/linux-arm64/` holds the verified stage-0 Rasm object and C header. CMake uses them to seed a compiler that then rebuilds Rasm and the Razum frontend for the native target.

`compiler/rasm/arm64/code_address.rz` materializes local function and relocatable literal addresses within the text section. `compiler/rasm/object/elf.rz` marks the ARM64 code and literal ranges for ELF tools. The ARM64 ELF relocation writers record code references to writable globals and initialized pointers. `internal_arm64_global_slot.c` allocates initialized and zero-fill globals for executables and libraries. Direct calls and function values share the ARM64 parameter layout in `compiler/rzc/codegen/internal/internal_arm64_parameters.c`.

`compiler/rzc/codegen/internal/internal_arm64_asm.c` parses ARM64 inline instructions. Its operand, instruction, and branch helpers lower to the shared encoder stream. `internal_arm64_link_asm.c` adds assembly units when their labels are referenced and records unresolved external calls for native linkers. `internal_arm64_listing.c` uses resolved positions and encoded bytes to render an optional listing. `load_program.c` selects `native-x64` and `native-arm64` consistently for embedded and disk modules.

`compiler/rzc/codegen/internal/internal_arm64_math_unary.c` selects native scalar math instructions for the standard routines that have a direct AArch64 equivalent.

The `exp2` and `fmod` directories under `libraries/math/real/` contain implementations selected by target CPU. ARM64's `exp2` reduces to a short polynomial interval. Its `fmod` uses integer arithmetic on the binary64 significands.

`libraries/math/real/trig/native-arm64/` contains the shared angle reduction and polynomial kernels for native ARM64 sine, cosine, and tangent. The floor module separates the architecture variants so source checks and imports select the same implementation.

`compiler/rzc/codegen/internal/internal_arm64_library_leaf.c` selects native routines for clocks, process environment access, file copies, and JSON string scanning. `libraries/time/linux/time_linux_ticks.rz` converts kernel clock values and checks overflow for both Linux CPUs.

`libraries/linux/abi/` contains the target-specific Linux syscall tables and file metadata layouts. `compiler/rzc/driver/load_program.c` selects the matching embedded modules before type checking. Filesystem routines share the file APIs across both Linux CPUs and use `compiler/rasm/arm64/write_copy_bytes.rz` for ARM64 buffer copies.

`libraries/linux/poll.rz` supplies deadline-aware descriptor waits to the Linux networking, process, and GUI libraries.

`libraries/linux/fork.rz` and `libraries/linux/dup_to.rz` provide child creation and descriptor redirection to the process and HTTPS client libraries.

`libraries/linux/epoll_wait.rz` shares event waiting across Linux CPUs. `LinuxEpollEvent` represents each kernel's event layout in `libraries/linux/abi/`. `libraries/http/server/linux/http_signal_action.rz` prepares the kernel's interrupt handler.

`compiler/rzc/codegen/internal/internal_arm64_thread_primitive.c` selects native thread operations. Rasm emits their ARM64 instructions from `compiler/rasm/arm64/write_thread_primitive.rz`. Thread lifecycle and channel logic share the Linux Razum sources.

`compiler/rasm/arm64/write_json_ascii_end.rz` scans 16 bytes at a time when the input contains a full block. It scans the tail or first candidate block byte by byte.

`libraries/gui/window/linux/gui_open_ex.rz` chooses the Wayland title bar height before window negotiation so the content size excludes the title bar. `gui_wl_clipboard_event.rz` uses the Linux ABI tables when masking signals during clipboard transfers.

`compiler/rasm/arm64/write_fill_pixels.rz` fills eight pixels per vector store. Wayland pixel copies pass a byte count to the overlap-aware copy routine.

`compiler/rzc/codegen/internal/internal_arm64_crypto_leaf.c` selects AES and GCM instructions for the Linux cryptography library. Rasm's `write_aes_cpu_features.rz` reads the startup capability vector. `write_aes_encrypt_hardware.rz` encodes the AES round loop, and `write_gcm_multiply_hardware.rz` encodes the GHASH field multiplication.

## Build a project

`rz` reads `razum.toml` and the lockfile. It resolves packages, selects targets and profiles, and invokes `rzc` for inputs that changed. It writes outputs and their build records together after a successful compile.

## Build the compiler

The build starts with a checksummed Rasm object in `compiler/rzc/bootstrap/`. That produces a recovery compiler, which builds the current Razum frontend and assembler. The finished compiler builds the project driver.

`compiler/rzc/frontend/checking/` holds the Razum name index. `index_declaration_names.c` supplies the declarations after prototype separation. The checker uses one table per namespace and keeps the first declaration for duplicate diagnostics. `find_declaration.c` implements the recovery compiler's list search. The checker drops the indexes before lowering mutates its declaration lists.

`scopes_name.c` uses the same index to find a function's lexical names. `scopes_declare.c` records the visible binding and its predecessor. `scopes_push_pop.c` restores predecessors when declarations leave scope or error recovery rewinds a statement.

`compiler/rzc/frontend/checking/same_shape.rz` compares structural types. `compiler/rzc/syntax/same_shape.c` checks the foreign record layouts at build time and retains the C recovery implementation. `same_keys.rz` compares map keys by length and bytes.

`compiler/rzc/frontend/checking/scalar_*.rz` implements numeric widening, literal fit, promotion, and mixed arithmetic. `compiler/rzc/checking/scalar_operand.c` passes the relevant expression fields and checks the layout of the shared type metadata table. The checker formats diagnostics after the Razum pass returns its decision.

`store_shape.rz` checks assignments and argument or return compatibility, including ownership and borrowing modes. `store_value.rz` handles the scalar and character-array cases. `cast_value.rz` and `compatible_addresses.rz` decide casts and pointer comparisons. The C checker supplies the expression facts and continues to run the ownership and lifetime passes.

`compiler/rasm/riscv64/instruction.rz` packs fixed-width RV64 register and immediate fields. `riscv64/executable.rz` uses the common ELF writer with the RISC-V machine identifier and LP64D flag. [RISC-V ELF ABI](https://riscv-non-isa.github.io/riscv-elf-psabi-doc/#_file_header)

`riscv64/lower.rz` translates the compiler's scalar instruction stream. It sizes the stream and records labels, then `relax.rz` selects direct branches and calls within their displacement limits. `lower_word.rz` emits the selected instruction sequence. `internal_riscv64_call.c` maps integer arguments to the first eight ABI registers and preserves stack alignment across nested calls.

`internal_riscv64_expression.c` lowers scalar expressions. `internal_riscv64_value.c` applies conversions at calls, returns, and stores. Aligned stack slots hold either width. Both 32-bit integer types are sign-extended in registers, including `uint`. Converting `uint` to a 64-bit integer zero-extends the low word. [RISC-V integer calling convention](https://riscv-non-isa.github.io/riscv-elf-psabi-doc/#_integer_calling_convention)

`riscv64/int_binary.rz` selects arithmetic by width and signedness. A zero divisor raises `SIGILL` before the hardware divide. `riscv64/immediate.rz` builds signed chunks with `LUI`, shifts and additions, sharing instruction sizing with emission. The initial sizing pass fills the widths used by branch relaxation.

`internal_riscv64_slot.c` lays out aligned scalar slots and fixed-length local arrays. `riscv64/stack_offset.rz` uses an immediate for nearby accesses and builds a temporary address for larger offsets. `internal_riscv64_initialize_array.c` stores list elements and clears the remaining elements. `internal_riscv64_index_slot.c` maps constant indices to stack offsets. `internal_riscv64_index.c` uses an unsigned comparison for dynamic indices and the shared loop range proof in optimized builds. The unsigned check rejects negative indices as well as indices at or above the length.

`internal_riscv64_array.c` lowers an array to its pointer and element count in `a0` and `a1`. Calls use consecutive integer argument slots and spill to aligned stack slots after `a7`. `internal_riscv64_save_parameters.c` validates incoming array lengths, including those from C callers, before a function can use them. `internal_riscv64_slice.c` checks the start before subtracting it from the length, then compares the requested count with the remainder. `internal_riscv64_bind_array.c` preserves the new pair while releasing a replaced owner. `internal_riscv64_replace_pointer.c` evaluates the replacement pointer before releasing a replaced owned pointer. `internal_riscv64_allocate.c` lowers both checked managed-array allocations and raw or checked pointer allocations (`new T` and `new T[n]`). `internal_riscv64_drops.c` follows the checker's cleanup lists for owned arrays and owned pointers through returns, blocks, and loop exits. The leaf allocator in `internal_riscv64_runtime.c` stores the mapping size in a header for `munmap`, so shortening a view preserves the original allocation size.

`internal_riscv64_float.c` lowers floating-point expressions. Operations use binary64. A `float` load, stored value, argument or result uses binary32. `riscv64/float_operation.rz` packs the arithmetic, comparison, and conversion instructions. `internal_riscv64_parameter_slots.c` assigns floating-point arguments to `fa0` through `fa7`, then falls back to the remaining integer argument registers or stack slots. [RISC-V floating-point calling convention](https://riscv-non-isa.github.io/riscv-elf-psabi-doc/#_hardware_floating_point_calling_convention)

`internal_riscv64_place.c` lowers addresses and indirection. Width-aware memory operations handle scalar and array storage from one to eight bytes. Entry reads the argument vector from the initial stack and preserves the initial pointer for the environment. `internal_riscv64_library_leaf.c` connects Linux calls, text primitives, and input functions to the runtime. `libraries/stdio/internal/native-riscv64/` reads lines and parses signed integers in Razum. `internal_riscv64_decimal.c` formats integers into a stack buffer and sends the result through the existing write loop.

`internal_riscv64_storage.c` validates inline record, owned-record, managed-array field, and nested array layouts. `internal_riscv64_initialize_stack.c` initializes them in place, using `internal_riscv64_clear_stack.c` for zero-filled regions and `internal_riscv64_copy.c` for string-initialized character arrays and aggregate copies or moves. Owned records pass into calls by reference, return into caller-provided storage passed in `t1` (`x6`, IR register `42`), move ownership by clearing source owner fields through `internal_riscv64_record_owners.c`, and evaluate replacements into temporary stack space via `internal_riscv64_record_call.c` before releasing replaced fields. `internal_riscv64_array.c`, `internal_riscv64_array_length.c`, and `internal_riscv64_index.c` read managed-array struct fields as base pointer and length pairs. `internal_riscv64_switch.c` lowers `switch` statements with immediate, 32-bit, and 64-bit case comparisons while preserving enclosing loop `continue` targets and owner cleanup. `internal_riscv64_global.c` shares the global slot and initializer layout with ARM64 and emits PC-relative addresses to a separate writable ELF `PT_LOAD` segment encoded by `compiler/rasm/bridge/encode_linux_riscv64.rz`, keeping zero-fill globals out of the file bytes and applying pointer fixups for strings and function labels. The generic Linux record layouts let the filesystem metadata and clock APIs use their shared implementations.

`internal_riscv64_map.c` and `internal_riscv64_map_byte.c` lower fixed-capacity maps, using `ENCODER_RDX` (`x13`) for key pointers across relaxed conditional branches. Function values use `TYPE_FUNCTION` with PC-relative `RISCV64_CODE_ADDRESS` loading and indirect calls through `CALL_REG` on `ENCODER_RISCV64_CALLEE` (`t2`, `x7`, IR register `43`). `compiler/rzc/driver/load_program.c` reuses the shared `libraries/math/` `native-arm64` pure-Razum modules for RISC-V64, and `internal_riscv64_math_unary.c` lowers `sqrt` (`fsqrt.d`) plus IEEE-754 guarded `floor`, `ceil`, and `trunc` (`fcvt.l.d`, `fcvt.d.l`, `fsgnj.d` preserving NaN, infinities, `|x| >= 2^52`, and signed zero).

`internal_riscv64_asm.c` traps `asm { ud2 }`. `internal_riscv64_copy_bytes.c`, `internal_riscv64_fill_pixels.c`, `internal_riscv64_copy_pixels.c`, `internal_riscv64_json_ascii_end.c` (using signed byte loads so `< 0x20` and `>= 0x80` fold into one compare), `internal_riscv64_write_error.c` (synchronized stderr writes), and `internal_riscv64_read_input_byte.c` provide the single-leaf library routines alongside `aes_cpu_features` returning zero for software AES/GCM and `http_signal_action`. `compiler/rasm/riscv64/thread_primitive.rz` and `internal_riscv64_thread_primitive.c` lower all 12 RV64A atomic, futex, and `clone` primitives. `internal_riscv64_output_lock.c` shares the futex mutex with ARM64 to serialize multi-threaded console and error output.

`compiler/rasm/riscv64/float_operation.rz` uses dynamic rounding (`rm = 111`) for rounding-mode-sensitive RV64D instructions, and `internal_riscv64_float_binary.c` guards ordered comparisons with quiet `feq.d` checks so quiet NaNs do not signal `NV`. `internal_riscv64_asm.c`, `riscv64_asm_*.c`, and `internal_riscv64_link_asm.c` support inline and imported RV64 assembly units using `RISCV64_ASM_WORD` raw encodings and shared label tracking in `arm64_assembly.h` (keeping `asm { nop }` rejected).

`internal_riscv64_listing.c` writes `-S`/`--asm` listings with `.word` instruction words and local slot offsets. `emit_riscv64_library.c`, `compiler/rasm/bridge/encode_riscv64_library.rz`, `encode_riscv64_payload.rz`, `compiler/rasm/riscv64/elf_text_relocations.rz`, and `elf_pointer_relocations.rz` emit LP64D (`e_flags = 4`) relocatable `.o` objects and `.so` shared libraries with C ABI headers. Object files emit one local `STT_NOTYPE` `.text` symbol per `R_RISCV_PCREL_LO12_I` site (with zero addend) so `ld.lld` resolves `HI20`/`LO12_I` pairs cleanly.

`compiler/rzc/bootstrap/linux-riscv64/` contains the pinned encoder object and ABI header for the first native build. The bootstrap compiles the encoder and frontend as RISC-V ELF objects. RISC-V object literals stay in the same section as their PC-relative loads. `internal_linux_helper_leaf.c` lowers embedded native executables for the archive and HTTPS libraries on ARM64 and RISC-V64.

## Linux kernel ABI

`target_cpu_from_name.c` supplies the CPU names used by `rzc --target` and `native-*` source selection. A port needs a CPU baseline and an ABI. Record byte order, pointer size, stack and alignment rules, floating-point calling convention, and the minimum tested kernel separately from tuning choices.

Reuse instruction lowering and ELF construction across each CPU family. Keep kernel entry, syscall numbers, argument packing, error translation, flags, and kernel record layouts under `libraries/linux/abi/` or the architecture's Rasm leaves. `filesystem`, `net`, and `process` use the shared Linux operations. Fixed-width public offsets and timestamps stay stable when a 32-bit kernel ABI needs two words or a different record layout. [Linux syscall conventions](https://www.kernel.org/pub/linux/docs/man-pages/book/man-pages-6.17.pdf#page=1065) · [Linux compatibility syscalls](https://www.kernel.org/doc/html/v6.18/process/adding-syscalls.html)

`libraries/linux/abi/native-asm-generic64/` holds the shared AArch64 and RISC-V64 numbers and record layouts. The architecture leaves supply the `renameat` availability and the directory and symlink flags. `internal_linux_syscall_leaf.c` shares argument movement and selects the target's instruction and syscall-number register. [Linux syscall table](https://github.com/torvalds/linux/blob/v6.12/scripts/syscall.tbl) · [Generic file flags](https://github.com/torvalds/linux/blob/v6.12/include/uapi/asm-generic/fcntl.h) · [AArch64 file flags](https://github.com/torvalds/linux/blob/v6.12/arch/arm64/include/uapi/asm/fcntl.h)

Select direct socket calls or `socketcall`, metadata and time variants, and wait operations at the kernel ABI boundary. Resolve known choices at compile time. When supported kernel versions differ, select the fallback in the shared Linux operation. Keep glibc, musl, and uClibc-ng choices with the native compiler and optional helpers. Standalone Linux program output can use the kernel directly. [Bootlin toolchains](https://toolchains.bootlin.com/toolchains.html)

Verify each profile with a restricted CPU model and a bootable kernel image. Compare emitted code and C record layouts with an independent toolchain. Test large files, sparse offsets, aligned and unaligned buffers, TCP and UDP loopback, and socket readiness. Measure executable size and memory and throughput on representative hardware before tuning the baseline.

Alpine builds the same sources against musl. Its package includes the compiler, the native helpers for the same C library, and an `alpine-x64` VS Code extension. The Linux download script selects the package before verifying its checksum. [Linux installation](docs/install.md#linux)

## Verify changes

The public repository builds and checks the installers. The private development repository holds examples, the full Windows and Linux suites, and benchmark sources. [Development guide](docs/development.md#verify-a-change)
