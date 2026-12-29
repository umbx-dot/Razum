rz@darwin_clock_gettime:
    sub rsp, 8
    call [iat@libSystem@_clock_gettime]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_nanosleep:
    sub rsp, 8
    call [iat@libSystem@_nanosleep]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_getentropy:
    sub rsp, 8
    call [iat@libSystem@_getentropy]
    movsxd rax, eax
    add rsp, 8
    ret
