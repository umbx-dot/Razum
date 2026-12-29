rz@darwin_getpid:
    sub rsp, 8
    call [iat@libSystem@_getpid]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_fork:
    sub rsp, 8
    call [iat@libSystem@_fork]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_execve:
    sub rsp, 8
    call [iat@libSystem@_execve]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_waitpid:
    sub rsp, 8
    call [iat@libSystem@_waitpid]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_kill:
    sub rsp, 8
    call [iat@libSystem@_kill]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_pipe:
    sub rsp, 8
    call [iat@libSystem@_pipe]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_dup2:
    sub rsp, 8
    call [iat@libSystem@_dup2]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_getenv:
    sub rsp, 8
    call [iat@libSystem@_getenv]
    add rsp, 8
    ret
rz@darwin_setenv:
    sub rsp, 8
    call [iat@libSystem@_setenv]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_unsetenv:
    sub rsp, 8
    call [iat@libSystem@_unsetenv]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_sysconf:
    sub rsp, 8
    call [iat@libSystem@_sysconf]
    add rsp, 8
    ret
rz@darwin_gethostname:
    sub rsp, 8
    call [iat@libSystem@_gethostname]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_signal:
    sub rsp, 8
    call [iat@libSystem@_signal]
    add rsp, 8
    ret
rz@darwin_mmap:
    sub rsp, 8
    call [iat@libSystem@_mmap]
    add rsp, 8
    ret
rz@darwin_munmap:
    sub rsp, 8
    call [iat@libSystem@_munmap]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_exit:
    sub rsp, 8
    call [iat@libSystem@_exit]
    add rsp, 8
    ret
