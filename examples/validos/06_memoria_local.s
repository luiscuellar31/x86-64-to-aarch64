; Prueba valida: variables locales en un marco de pila reservado (rbp)
inicio:
    push rbp
    mov rbp, rsp
    sub rsp, 32
    mov [rbp - 8], rax
    mov [rbp - 16], rbx
    mov rcx, [rbp - 8]
    mov rdx, [rbp - 16]
    add rcx, rdx
    mov [rbp - 24], rcx
    mov rsp, rbp
    pop rbp
    ret
