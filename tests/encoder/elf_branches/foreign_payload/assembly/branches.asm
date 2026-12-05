EXTERN rz_foreign_a, rz_foreign_b, rz_direct, rz_unused
extern rz_foreign_a

section .bss
rz@plt_state: resd 1

section .rodata
rz@plt_argument: dd 40

section .text
rz@plt_entry:
    sub rsp, 8
    mov edi, [rel rz@plt_argument]
    call rz_foreign_a wrt ..plt
    add rsp, 8
    cmp dword [rel rz@plt_state], 0
    mov dword [rel rz@plt_state], 1
    jne rz_foreign_b WRT ..plt
    mov edi, eax
    jmp near rz_foreign_a wrt ..plt

rz@pc32_entry:
    mov edi, 20
    jmp rz_direct
