rz@write_newline:
    sub rsp, 56
    lea rcx, [rz@newline]
    mov edx, 1
    call rz@write
    mov rax, [rz@output_console]
    test rax, rax
    jnz .known
    mov [rsp + 32], rdi
    mov [rsp + 40], rsi
    mov edi, 1
    call [iat@libSystem@_isatty]
    mov rdi, [rsp + 32]
    mov rsi, [rsp + 40]
    test eax, eax
    mov eax, 2
    jz .store
    mov eax, 1
.store:
    mov [rz@output_console], rax
.known:
    cmp rax, 1
    jne .done
    call rz@flush
.done:
    add rsp, 56
    ret

rz@newline: db 10
