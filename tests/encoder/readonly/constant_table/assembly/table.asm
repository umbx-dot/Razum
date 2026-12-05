SeCtIoN .rodata AlIgN=128 progbits alloc noexec nowrite
rz@table_first: DB `\x0c`, "", '', 0, 0, 0, 0, 0, 0, 0
    TiMeS (600 - 1) DQ 0x1234
SeCtIoN .rodata align=64
rz@table_last: dq 30

SECTION .text
rz@table_result: push rsi
    mov sil, [rel rz@table_first]
    movzx eax, sil
    pop rsi
    mov edx, [rel rz@table_last]
    add eax, edx
    lea rdx, [rel rz@table_first]
    and edx, 127
    add eax, edx
    ret
