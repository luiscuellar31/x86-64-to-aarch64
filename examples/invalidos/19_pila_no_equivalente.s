; Prueba invalida: tras dos push, [rsp + 8] no apunta al mismo dato en x86-64 y en AArch64
inicio:
    push rax
    push rbx
    mov rcx, [rsp + 8]
    pop rbx
    pop rax
    ret
