extern foreign_add_two, foreign_alternate, foreign_zero_times, foreign_unused
EXTERN foreign_add_two

section .bss
rz@foreign_state: resd 1

section .rdata
rz@foreign_argument: dd 40

section .text
rz@foreign_entry:
    jmp rz@foreign_named

section .text$foreign code align=32
rz@foreign_named:
    times 0 call foreign_zero_times
    sub rsp, 40
    mov ecx, [rel rz@foreign_argument]
    call foreign_add_two
    add rsp, 40
    cmp dword [rel rz@foreign_state], 0
    mov dword [rel rz@foreign_state], 1
    jne foreign_alternate
    mov ecx, eax
    jmp near foreign_add_two

section .text
