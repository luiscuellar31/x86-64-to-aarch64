; Prueba invalida: 5000 no cabe en el inmediato de 12 bits de add en AArch64
inicio:
    add rax, 5000
    ret
