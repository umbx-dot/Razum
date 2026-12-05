rz@encoder_label_probe: jmp .done
    align 256, db 0
    mov eax, 255
.done:
    lea rax, [rel .result]
    mov [rsp + 8], rax
    JMP QWORD [RSP + 8]
    mov eax, 254
.result: mov eax, 11
    ret
