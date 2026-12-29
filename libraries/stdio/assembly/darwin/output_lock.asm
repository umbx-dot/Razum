rz@lock_output:
    mov eax, 1
    xchg eax, [rz@output_lock]
    test eax, eax
    jnz .contended
    ret
.contended:
    push rcx
    push rdx
    push r8
    push r9
    push r10
    push r11
    push rsi
    push rdi
    sub rsp, 40
.wait:
    mov ecx, 64
.spin:
    pause
    cmp dword [rz@output_lock], 0
    je .try
    dec ecx
    jnz .spin
    call [iat@libSystem@_sched_yield]
    jmp .wait
.try:
    mov eax, 1
    xchg eax, [rz@output_lock]
    test eax, eax
    jnz .wait
    add rsp, 40
    pop rdi
    pop rsi
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdx
    pop rcx
    ret

rz@unlock_output:
    mov dword [rz@output_lock], 0
    ret
