bits 64
org 0x400000
    db 0x7f, "ELF", 2, 1, 1, 0
    dq 0
    dw 2, 62
    dd 1
    dq entry, 64, 0
    dd 0
    dw 64, 56, 2, 64, 0, 0

    dd 1, 5
    dq 0, 0x400000, 0x400000, end_of_file - $$, end_of_file - $$, 4096
    dd 0x6474e551, 6
    dq 0, 0, 0, 0, 0, 16

entry:
    call write_message
    mov eax, 60
    mov edi, 0
    syscall
write_message:
    mov eax, 1
    mov edi, 1
    mov esi, message
    mov edx, (end_of_file - message)
    syscall
    ret
message:
    db "Hello from the Razum encoder!", 10
end_of_file:
