%define SECTION_DATA_ALIGNMENT 512
section .data progbits alloc noexec write align=SECTION_DATA_ALIGNMENT
%undef SECTION_DATA_ALIGNMENT
    align 256, db 0
rz@section_value: dq (1 << 63) | (37 + 5)
    times (8 >> 1) db 0x43, 0x28
    db "semi;comma,", 'backslash\raw', `\x2e`, 0
    dw "xy", "z"
    dd `line\n`, 1

segment .text align=256 PROGBITS EXEC ALLOC NOWRITE
rz@section_increment:
    jmp .increment
    align 128, db 0
.increment:
    lock btr qword [rel rz@section_value], 63
    mov rax, [rel rz@section_value]
    lea rdx, [rel rz@section_value]
    and edx, 511
    add rax, rdx
    add rax, 1
    mov [rel rz@section_value], rax
    ret
    movbe eax, [rel rz@section_value]
    rorx eax, [rel rz@section_value], 3
    crc32 edx, word [rel rz@section_value]
    fstcw [rel rz@section_value]
