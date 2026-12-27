rz@coro_switch:
    mov qword [rcx + 0], rbx
    mov qword [rcx + 8], rbp
    mov qword [rcx + 16], rdi
    mov qword [rcx + 24], rsi
    mov qword [rcx + 32], r12
    mov qword [rcx + 40], r13
    mov qword [rcx + 48], r14
    mov qword [rcx + 56], r15
    lea rax, [rsp + 8]
    mov qword [rcx + 64], rax
    mov rax, qword [rsp]
    mov qword [rcx + 72], rax
    movups [rcx + 80], xmm6
    movups [rcx + 96], xmm7
    movups [rcx + 112], xmm8
    movups [rcx + 128], xmm9
    movups [rcx + 144], xmm10
    movups [rcx + 160], xmm11
    movups [rcx + 176], xmm12
    movups [rcx + 192], xmm13
    movups [rcx + 208], xmm14
    movups [rcx + 224], xmm15
    db 0x65, 0x48, 0x8b, 0x04, 0x25, 0x08, 0x00, 0x00, 0x00
    mov qword [rcx + 240], rax
    db 0x65, 0x48, 0x8b, 0x04, 0x25, 0x10, 0x00, 0x00, 0x00
    mov qword [rcx + 248], rax
    mov rax, qword [rdx + 240]
    db 0x65, 0x48, 0x89, 0x04, 0x25, 0x08, 0x00, 0x00, 0x00
    mov rax, qword [rdx + 248]
    db 0x65, 0x48, 0x89, 0x04, 0x25, 0x10, 0x00, 0x00, 0x00
    movups xmm6, [rdx + 80]
    movups xmm7, [rdx + 96]
    movups xmm8, [rdx + 112]
    movups xmm9, [rdx + 128]
    movups xmm10, [rdx + 144]
    movups xmm11, [rdx + 160]
    movups xmm12, [rdx + 176]
    movups xmm13, [rdx + 192]
    movups xmm14, [rdx + 208]
    movups xmm15, [rdx + 224]
    mov rbx, qword [rdx + 0]
    mov rbp, qword [rdx + 8]
    mov rdi, qword [rdx + 16]
    mov rsi, qword [rdx + 24]
    mov r12, qword [rdx + 32]
    mov r13, qword [rdx + 40]
    mov r14, qword [rdx + 48]
    mov r15, qword [rdx + 56]
    mov rsp, qword [rdx + 64]
    mov rax, qword [rdx + 72]
    jmp rax

rz@coro_trampoline:
    mov rcx, r13
    sub rsp, 32
    call r12
    add rsp, 32
    mov rcx, r15
    sub rsp, 32
    call r14
    ud2

rz@coro_get_rsp:
    mov rax, rsp
    ret

rz@coro_trampoline_addr:
    lea rax, [rel rz@coro_trampoline]
    ret
