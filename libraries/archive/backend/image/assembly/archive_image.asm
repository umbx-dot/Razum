rz@archive_image:
    lea rax, [rel archive@image_start]
    mov qword [rcx], archive@image_end - archive@image_start
    ret
