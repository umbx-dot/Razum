section .bss
rz@zero_first: resq 1
rz@zero_buffer:
    resb (2 << 20)
rz@zero_last:
    resd 1

section .text
rz@zero_fill_probe: mov eax, [rel rz@zero_last]
    mov edx, [rel rz@zero_first]
    add eax, edx
    mov dword [rel rz@zero_first], 5
    mov dword [rel rz@zero_last], 22
    mov edx, [rel rz@zero_first]
    add eax, edx
    mov edx, [rel rz@zero_last]
    add eax, edx
    ret
