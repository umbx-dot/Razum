# Assembly in Razum

Use an `asm` block for inline x86-64 instructions. Rasm also reads imported assembly files. Use the calling convention for the target system and preserve any registers your ABI requires.

## Registers and memory

Rasm accepts Intel-style operands. Put memory addresses in brackets and give the access width when the instruction cannot infer it.

```nasm
mov rax, [rbx + rcx * 4 + 8]
mov dword [rax], 42
lea rdx, [rel table]
```

- Addresses can use a base, an index scaled by 1, 2, 4, or 8, and a displacement.
- Use `rel` for instruction-relative references and `abs` for an absolute address.
- Use matching 32-bit base and index registers to request 32-bit address arithmetic.
- High byte registers such as `ah` are unavailable when an instruction needs a REX prefix.
- Use the required CPU instruction set when writing BMI, SSE, AVX, or AES instructions. See the [Intel instruction reference](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html).

## Labels and data

A label beginning with a dot belongs to the previous nonlocal label. An instruction or directive can follow a label on the same line.

| Directive | Use |
|---|---|
| `db`, `dw`, `dd`, `dq` | Write one-, two-, four-, or eight-byte values |
| `resb`, `resw`, `resd`, `resq` | Reserve zero-initialized storage |
| `align`, `alignb` | Align initialized data or reserved storage |
| `times` | Repeat an instruction or data directive |
| `%include`, `incbin` | Include assembly source or file bytes |

Declare `.text` for code, `.data` for writable data, `.rodata` or `.rdata` for read-only data, and `.bss` for uninitialized storage. Named sections and relocations are available with `--object`. Return an imported unit to `.text` before defining its next Rasm entry point.

## Macros and conditions

Use `%define NAME value` for a single-line macro. Put the parenthesis immediately after a parameterized name. Use `%xdefine` for expansion at definition time and `%undef` to remove a definition.

```nasm
%define RETURN(value) mov eax, value
%macro LOAD 2
    mov %1, %2
%endmacro
```

Multiline macros use `%macro` and `%endmacro`. Arguments are `%1`, `%2`, and so on. `%%label` is local to one expansion. The preprocessor handles conditional assembly, nested macros, and repetitions with `%rep`. It accepts at most 16 arguments per macro and nests macro calls to 16 levels.

Use `%ifdef` to test for a definition, `%if` for an integer expression, and `%ifidn` to compare tokens. Close the conditional with `%endif`. An included file closes its own conditional blocks. [Macro and directive reference](https://www.nasm.us/doc/nasm05.html)

## Inspect the result

Run `rzc file.rz --asm` to keep the listing with a normal build. Run `rzc file.rz -S` to emit the listing alone. Rasm reports an unsupported operand or directive before replacing an existing output.

[Compiler output](codegen.md) · [Inline assembly and the language](language.md#asm-blocks)

## Linux ARM64

Use AArch64 instruction syntax for `--target linux-arm64`. Put CPU-specific modules and assembly in `native-arm64/` or `native-x64/` within the imported folder. Common source files can call the same function on both targets.

```razum
int answer() {
    asm {
        mov w0, #42
        ret
    }
}
```

Inline `ret` returns through the enclosing Razum function's epilogue. Imported assembly functions manage their own frames. A local operand such as `[sp + .count]` uses the enclosing function's stack slot. Preserve the callee-saved registers required by AAPCS64.

Supported forms include scalar `mov`, `ldr`, `str`, `add`, `sub`, `cmp`, `fmov`, FPCR and FPSR access, `b`, `b.<condition>`, `bl`, `blr`, `ret`, and `nop`. Use `.word` or `.inst` to emit a 32-bit instruction word. A dot label is local to its assembly block or imported file.

ARM64 objects may use `extern` or `.extern` for native functions. Rasm emits call and jump relocations. Link the object with the external symbols using the system linker. An inline `ret` restores the Razum stack frame. In a function with managed values, return through a Razum statement so cleanup can run.
