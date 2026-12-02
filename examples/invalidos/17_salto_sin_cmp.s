; Prueba invalida: el salto depende de las flags de sub, que AArch64 no actualiza
inicio:
    mov rcx, 3
bucle:
    sub rcx, 1
    jne bucle
    ret
