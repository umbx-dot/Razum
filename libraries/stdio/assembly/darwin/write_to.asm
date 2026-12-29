rz@write_to:
    push rbx
    push r12
    push r13
    push rsi
    push rdi
    mov rbx, rcx
    mov r12, rdx
    mov r13, r8
.again:
    test r13, r13
    jz .done
    mov rdi, rbx
    mov rsi, r12
    mov rdx, r13
    call [iat@libSystem@_write]
    test rax, rax
    jle .done
    add r12, rax
    sub r13, rax
    jmp .again
.done:
    pop rdi
    pop rsi
    pop r13
    pop r12
    pop rbx
    ret
