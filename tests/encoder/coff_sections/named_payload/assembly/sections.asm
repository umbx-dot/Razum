%define CUSTOM_TEXT_ALIGN 64

section .data$counter data align=16
rz@named_counter: dd 3

section .rdata$values rdata align=32
rz@named_argument: dd 40

section .bss
rz@named_temporary: resd 1

section .rdata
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

section .text$hot code align=CUSTOM_TEXT_ALIGN
rz@named_hot:
    mov rdx, [rel rz@named_pointer]
    mov eax, [rdx]
    jmp near .resumed

section .rdata$values
    db 0xaa

section .text$hot align=128
    align 8, db 0
.resumed:
    cmp dword [rel rz@named_counter], 3
    jne rz@named_default
    mov dword [rel rz@named_counter], 4
    mov [rel rz@named_temporary], eax
    jmp rz@named_cold

segment .cold code align=8
rz@named_cold:
    mov eax, [rel rz@named_temporary]
    add eax, 2
    ret

section .text
%undef CUSTOM_TEXT_ALIGN
