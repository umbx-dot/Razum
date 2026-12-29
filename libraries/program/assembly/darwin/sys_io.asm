rz@darwin_write:
    sub rsp, 8
    call [iat@libSystem@_write]
    add rsp, 8
    ret
rz@darwin_read:
    sub rsp, 8
    call [iat@libSystem@_read]
    add rsp, 8
    ret
rz@darwin_open:
    sub rsp, 8
    xor eax, eax
    call [iat@libSystem@_open]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_close:
    sub rsp, 8
    call [iat@libSystem@_close]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_lseek:
    sub rsp, 8
    call [iat@libSystem@_lseek]
    add rsp, 8
    ret
rz@darwin_stat:
    sub rsp, 8
    call [iat@libSystem@_stat$INODE64]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_fstat:
    sub rsp, 8
    call [iat@libSystem@_fstat$INODE64]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_unlink:
    sub rsp, 8
    call [iat@libSystem@_unlink]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_mkdir:
    sub rsp, 8
    call [iat@libSystem@_mkdir]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_rmdir:
    sub rsp, 8
    call [iat@libSystem@_rmdir]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_rename:
    sub rsp, 8
    call [iat@libSystem@_rename]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_getcwd:
    sub rsp, 8
    call [iat@libSystem@_getcwd]
    add rsp, 8
    ret
rz@darwin_chdir:
    sub rsp, 8
    call [iat@libSystem@_chdir]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_opendir:
    sub rsp, 8
    call [iat@libSystem@_opendir]
    add rsp, 8
    ret
rz@darwin_readdir:
    sub rsp, 8
    call [iat@libSystem@_readdir$INODE64]
    add rsp, 8
    ret
rz@darwin_closedir:
    sub rsp, 8
    call [iat@libSystem@_closedir]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_isatty:
    sub rsp, 8
    call [iat@libSystem@_isatty]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_errno:
    sub rsp, 8
    call [iat@libSystem@___error]
    movsxd rax, dword [rax]
    add rsp, 8
    ret
