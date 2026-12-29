rz@darwin_socket:
    sub rsp, 8
    call [iat@libSystem@_socket]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_connect:
    sub rsp, 8
    call [iat@libSystem@_connect]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_bind:
    sub rsp, 8
    call [iat@libSystem@_bind]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_listen:
    sub rsp, 8
    call [iat@libSystem@_listen]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_accept:
    sub rsp, 8
    call [iat@libSystem@_accept]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_setsockopt:
    sub rsp, 8
    call [iat@libSystem@_setsockopt]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_getsockopt:
    sub rsp, 8
    call [iat@libSystem@_getsockopt]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_getsockname:
    sub rsp, 8
    call [iat@libSystem@_getsockname]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_sendto:
    sub rsp, 8
    call [iat@libSystem@_sendto]
    add rsp, 8
    ret
rz@darwin_recvfrom:
    sub rsp, 8
    call [iat@libSystem@_recvfrom]
    add rsp, 8
    ret
rz@darwin_shutdown:
    sub rsp, 8
    call [iat@libSystem@_shutdown]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_poll:
    sub rsp, 8
    call [iat@libSystem@_poll]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_getaddrinfo:
    sub rsp, 8
    call [iat@libSystem@_getaddrinfo]
    movsxd rax, eax
    add rsp, 8
    ret
rz@darwin_freeaddrinfo:
    sub rsp, 8
    call [iat@libSystem@_freeaddrinfo]
    add rsp, 8
    ret
rz@darwin_fcntl:
    sub rsp, 8
    xor eax, eax
    call [iat@libSystem@_fcntl]
    movsxd rax, eax
    add rsp, 8
    ret
