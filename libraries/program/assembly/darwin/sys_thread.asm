rz@darwin_pthread_create:
    sub rsp, 8
    call [iat@libSystem@_pthread_create]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_pthread_join:
    sub rsp, 8
    call [iat@libSystem@_pthread_join]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_pthread_detach:
    sub rsp, 8
    call [iat@libSystem@_pthread_detach]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_sched_yield:
    sub rsp, 8
    call [iat@libSystem@_sched_yield]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_thread_trampoline:
    sub rsp, 40
    mov rax, qword [rdi]
    mov rcx, qword [rdi + 8]
    call rax
    xor eax, eax
    add rsp, 40
    ret
rz@darwin_thread_trampoline_addr:
    lea rax, [rel rz@darwin_thread_trampoline]
    ret
