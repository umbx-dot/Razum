%define NAMED_ALIGN 64

section .data.counter progbits alloc noexec write align=16
rz@named_counter: dd 3

section .constants.sums progbits alloc noexec nowrite align=32
rz@named_argument: dd 40

section .bss
rz@named_temporary: resd 1

section .rodata
rz@named_adjust: dd 29

section .data
rz@named_pointer: dq pe@base + rz@named_argument

section .text
rz@named_dispatch:
    call rz@named_hot
    ret
rz@named_default:
    sub eax, [rel rz@named_adjust]
    ret

section .text.hot progbits alloc exec nowrite align=NAMED_ALIGN
rz@named_hot:
    mov rdx, [rel rz@named_pointer]
    mov eax, [rdx]
    jmp near .resumed

section .constants.sums
    db 0xaa

section .text.hot align=128
    align 8, db 0
.resumed:
    cmp dword [rel rz@named_counter], 3
    jne rz@named_default
    mov dword [rel rz@named_counter], 4
    mov [rel rz@named_temporary], eax
    jmp rz@named_cold

segment .text.cold progbits alloc exec readonly align=8
rz@named_cold:
    mov eax, [rel rz@named_temporary]
    add eax, 2
    ret

section .text
%undef NAMED_ALIGN
