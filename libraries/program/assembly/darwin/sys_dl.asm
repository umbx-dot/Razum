rz@darwin_dlopen:
    push rbp
    mov rbp, rsp
    and rsp, -16
    call [iat@libSystem@_dlopen]
    mov rsp, rbp
    pop rbp
    ret
rz@darwin_dlsym:
    push rbp
    mov rbp, rsp
    and rsp, -16
    call [iat@libSystem@_dlsym]
    mov rsp, rbp
    pop rbp
    ret
rz@darwin_dlclose:
    push rbp
    mov rbp, rsp
    and rsp, -16
    call [iat@libSystem@_dlclose]
    movsxd rax, eax
    mov rsp, rbp
    pop rbp
    ret
rz@darwin_ccall0:
    push rbp
    mov rbp, rsp
    and rsp, -16
    call r11
    mov rsp, rbp
    pop rbp
    ret
rz@darwin_ccall_ret_point:
    push rbp
    mov rbp, rsp
    and rsp, -16
    sub rsp, 16
    mov [rsp], rdx
    mov [rsp + 8], rcx
    call r11
    mov r9, [rsp]
    mov r10, [rsp + 8]
    movsd [r9], xmm0
    movsd [r10], xmm1
    mov rsp, rbp
    pop rbp
    ret
rz@darwin_ccall_rect:
    push rbp
    mov rbp, rsp
    and rsp, -16
    sub rsp, 32
    movsd [rsp], xmm0
    movsd [rsp + 8], xmm1
    movsd [rsp + 16], xmm2
    movsd [rsp + 24], xmm3
    call r11
    mov rsp, rbp
    pop rbp
    ret
rz@darwin_ccall_cgimage:
    push rbp
    mov rbp, rsp
    and rsp, -16
    sub rsp, 48
    mov rax, [r10]
    mov [rsp], rax
    mov rax, [r10 + 8]
    mov [rsp + 8], rax
    mov rax, [r10 + 16]
    mov [rsp + 16], rax
    mov rax, [r10 + 24]
    test rax, rax
    setne al
    movzx eax, al
    mov [rsp + 24], rax
    mov rax, [r10 + 32]
    mov [rsp + 32], rax
    call r11
    mov rsp, rbp
    pop rbp
    ret
