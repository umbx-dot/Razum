rz@allocate:
    push rbx
    push rsi
    push rdi
    push r12
    sub rsp, 8
    cmp rcx, -4160
    ja .failed
    lea rax, [rcx + 16]
    cmp rax, 32768
    ja .large
    mov r12d, 16
    xor ebx, ebx
.class:
    cmp r12, rax
    jae .lock
    shl r12, 1
    inc ebx
    jmp .class
.lock:
    mov eax, 1
    xchg eax, [rz@heap_lock]
    test eax, eax
    jz .locked
    pause
    jmp .lock
.locked:
    lea rdx, [rz@free_lists]
    mov rax, [rdx + rbx*8]
    test rax, rax
    jz .carve
    mov rcx, [rax]
    mov [rdx + rbx*8], rcx
    mov dword [rz@heap_lock], 0
    mov [rax], r12
    mov [rax + 8], rbx
    mov rdx, rax
    lea rdi, [rax + 16]
    lea rcx, [r12 - 16]
    shr rcx, 3
    xor eax, eax
    rep stosq
    lea rax, [rdx + 16]
    jmp .return
.carve:
    mov rax, [rz@heap_next]
    mov rcx, [rz@heap_end]
    sub rcx, rax
    cmp rcx, r12
    jae .take
    xor edi, edi
    mov esi, 4194304
    mov edx, 3
    mov ecx, 0x1002
    mov r8, -1
    xor r9d, r9d
    call [iat@libSystem@_mmap]
    cmp rax, -1
    je .failed_locked
    lea rcx, [rax + 4194304]
    mov [rz@heap_end], rcx
.take:
    lea rcx, [rax + r12]
    mov [rz@heap_next], rcx
    mov dword [rz@heap_lock], 0
    mov [rax], r12
    mov [rax + 8], rbx
    add rax, 16
    jmp .return
.large:
    lea rbx, [rcx + 4159]
    and rbx, -4096
    xor edi, edi
    mov rsi, rbx
    mov edx, 3
    mov ecx, 0x1002
    mov r8, -1
    xor r9d, r9d
    call [iat@libSystem@_mmap]
    cmp rax, -1
    je .failed
    mov [rax + 48], rbx
    mov qword [rax + 56], -1
    add rax, 64
    jmp .return
.failed_locked:
    mov dword [rz@heap_lock], 0
.failed:
    xor eax, eax
.return:
    add rsp, 8
    pop r12
    pop rdi
    pop rsi
    pop rbx
    ret
