# Ejemplos Traducidos

> Documento generado desde el núcleo del traductor con el objetivo `conocimiento` de CMake. No se edita a mano: cada regla, explicación y diagnóstico es lo que el traductor produce.

Programas completos de `examples/validos/` con su traducción y la regla aplicada a cada línea.

---

## 01_mov_basico.s

Programa x86-64:

```asm
; Prueba valida: movimiento basico con inmediatos y registros
mov rax, 42
mov rbx, rax
ret
```

Traducción AArch64:

```asm
    mov x0, #42
    mov x19, x0
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 2 | `mov rax, 42` | `mov x0, #42` | MOV_REG_IMM |
| 3 | `mov rbx, rax` | `mov x19, x0` | MOV_REG_REG |
| 4 | `ret` | `ret` | RET_SIMPLE |

---

## 02_aritmetica_basica.s

Programa x86-64:

```asm
; Prueba valida: operaciones aritmeticas basicas (add, sub)
mov rax, 100
add rax, 25
sub rax, 5
ret
```

Traducción AArch64:

```asm
    mov x0, #100
    add x0, x0, #25
    sub x0, x0, #5
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 2 | `mov rax, 100` | `mov x0, #100` | MOV_REG_IMM |
| 3 | `add rax, 25` | `add x0, x0, #25` | ARITH_ADD_IMM |
| 4 | `sub rax, 5` | `sub x0, x0, #5` | ARITH_SUB_IMM |
| 5 | `ret` | `ret` | RET_SIMPLE |

---

## 03_programa_simple.s

Programa x86-64:

```asm
; Prueba valida: programa con etiquetas, movimiento y calculos
inicio:
    mov rax, 10
    mov rbx, 20
    add rax, rbx
    sub rax, 2
    ret
```

Traducción AArch64:

```asm
inicio:
    mov x0, #10
    mov x19, #20
    add x0, x0, x19
    sub x0, x0, #2
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 2 | `inicio:` | `inicio:` | ETIQUETA |
| 3 | `mov rax, 10` | `mov x0, #10` | MOV_REG_IMM |
| 4 | `mov rbx, 20` | `mov x19, #20` | MOV_REG_IMM |
| 5 | `add rax, rbx` | `add x0, x0, x19` | ARITH_ADD_REG |
| 6 | `sub rax, 2` | `sub x0, x0, #2` | ARITH_SUB_IMM |
| 7 | `ret` | `ret` | RET_SIMPLE |

---

## 04_operaciones_logicas.s

Programa x86-64:

```asm
; Prueba valida: operaciones logicas a nivel de bits (and, or, xor)
inicio:
    mov rax, 255
    and rax, 15
    mov rbx, 16
    or rax, rbx
    xor rax, rax
    ret
```

Traducción AArch64:

```asm
inicio:
    mov x0, #255
    and x0, x0, #15
    mov x19, #16
    orr x0, x0, x19
    eor x0, x0, x0
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 2 | `inicio:` | `inicio:` | ETIQUETA |
| 3 | `mov rax, 255` | `mov x0, #255` | MOV_REG_IMM |
| 4 | `and rax, 15` | `and x0, x0, #15` | LOGIC_AND_IMM |
| 5 | `mov rbx, 16` | `mov x19, #16` | MOV_REG_IMM |
| 6 | `or rax, rbx` | `orr x0, x0, x19` | LOGIC_OR_REG |
| 7 | `xor rax, rax` | `eor x0, x0, x0` | LOGIC_XOR_REG |
| 8 | `ret` | `ret` | RET_SIMPLE |

---

## 05_control_flujo.s

Programa x86-64:

```asm
; Prueba valida: comparacion y control de flujo condicional/incondicional
inicio:
    mov rax, 10
    mov rbx, 20
    cmp rax, rbx
    jl es_menor
    jmp fin

es_menor:
    mov rax, 1

fin:
    ret
```

Traducción AArch64:

```asm
inicio:
    mov x0, #10
    mov x19, #20
    cmp x0, x19
    b.lt es_menor
    b fin
es_menor:
    mov x0, #1
fin:
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 2 | `inicio:` | `inicio:` | ETIQUETA |
| 3 | `mov rax, 10` | `mov x0, #10` | MOV_REG_IMM |
| 4 | `mov rbx, 20` | `mov x19, #20` | MOV_REG_IMM |
| 5 | `cmp rax, rbx` | `cmp x0, x19` | COND_CMP_REG |
| 6 | `jl es_menor` | `b.lt es_menor` | JUMP_COND_LT |
| 7 | `jmp fin` | `b fin` | JUMP_UNCOND |
| 9 | `es_menor:` | `es_menor:` | ETIQUETA |
| 10 | `mov rax, 1` | `mov x0, #1` | MOV_REG_IMM |
| 12 | `fin:` | `fin:` | ETIQUETA |
| 13 | `ret` | `ret` | RET_SIMPLE |

---

## 06_memoria_local.s

Programa x86-64:

```asm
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
```

Traducción AArch64:

```asm
inicio:
    str x29, [sp, #-16]!
    mov x29, sp
    sub sp, sp, #32
    str x0, [x29, #-8]
    str x19, [x29, #-16]
    ldr x4, [x29, #-8]
    ldr x3, [x29, #-16]
    add x4, x4, x3
    str x4, [x29, #-24]
    mov sp, x29
    ldr x29, [sp], #16
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 2 | `inicio:` | `inicio:` | ETIQUETA |
| 3 | `push rbp` | `str x29, [sp, #-16]!` | STACK_PUSH_REG |
| 4 | `mov rbp, rsp` | `mov x29, sp` | MOV_REG_REG |
| 5 | `sub rsp, 32` | `sub sp, sp, #32` | ARITH_SUB_IMM |
| 6 | `mov [rbp - 8], rax` | `str x0, [x29, #-8]` | MEM_STORE_STACK |
| 7 | `mov [rbp - 16], rbx` | `str x19, [x29, #-16]` | MEM_STORE_STACK |
| 8 | `mov rcx, [rbp - 8]` | `ldr x4, [x29, #-8]` | MEM_LOAD_STACK |
| 9 | `mov rdx, [rbp - 16]` | `ldr x3, [x29, #-16]` | MEM_LOAD_STACK |
| 10 | `add rcx, rdx` | `add x4, x4, x3` | ARITH_ADD_REG |
| 11 | `mov [rbp - 24], rcx` | `str x4, [x29, #-24]` | MEM_STORE_STACK |
| 12 | `mov rsp, rbp` | `mov sp, x29` | MOV_REG_REG |
| 13 | `pop rbp` | `ldr x29, [sp], #16` | STACK_POP_REG |
| 14 | `ret` | `ret` | RET_SIMPLE |

---

## 07_stack_prologo_epilogo.s

Programa x86-64:

```asm
; Prueba valida: prologo, stack y epilogo canonico
inicio:
    push rbp
    mov rbp, rsp
    push rbx
    mov rbx, 10
    mov rax, rbx
    pop rbx
    mov rsp, rbp
    pop rbp
    ret
```

Traducción AArch64:

```asm
inicio:
    str x29, [sp, #-16]!
    mov x29, sp
    str x19, [sp, #-16]!
    mov x19, #10
    mov x0, x19
    ldr x19, [sp], #16
    mov sp, x29
    ldr x29, [sp], #16
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 2 | `inicio:` | `inicio:` | ETIQUETA |
| 3 | `push rbp` | `str x29, [sp, #-16]!` | STACK_PUSH_REG |
| 4 | `mov rbp, rsp` | `mov x29, sp` | MOV_REG_REG |
| 5 | `push rbx` | `str x19, [sp, #-16]!` | STACK_PUSH_REG |
| 6 | `mov rbx, 10` | `mov x19, #10` | MOV_REG_IMM |
| 7 | `mov rax, rbx` | `mov x0, x19` | MOV_REG_REG |
| 8 | `pop rbx` | `ldr x19, [sp], #16` | STACK_POP_REG |
| 9 | `mov rsp, rbp` | `mov sp, x29` | MOV_REG_REG |
| 10 | `pop rbp` | `ldr x29, [sp], #16` | STACK_POP_REG |
| 11 | `ret` | `ret` | RET_SIMPLE |

---

## 08_llamadas_funciones.s

Programa x86-64:

```asm
; Prueba valida: llamada a subrutina sencilla con paso de argumentos y retorno
inicio:
    mov rdi, 10
    mov rsi, 20
    call sumar
    ret

sumar:
    add rdi, rsi
    mov rax, rdi
    ret
```

Traducción AArch64:

```asm
inicio:
    mov x1, #10
    mov x2, #20
    str x30, [sp, #-16]!
    bl sumar
    ldr x30, [sp], #16
    ret
sumar:
    add x1, x1, x2
    mov x0, x1
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 2 | `inicio:` | `inicio:` | ETIQUETA |
| 3 | `mov rdi, 10` | `mov x1, #10` | MOV_REG_IMM |
| 4 | `mov rsi, 20` | `mov x2, #20` | MOV_REG_IMM |
| 5 | `call sumar` | `str x30, [sp, #-16]!`<br>`bl sumar`<br>`ldr x30, [sp], #16` | CALL_DIRECT |
| 6 | `ret` | `ret` | RET_SIMPLE |
| 8 | `sumar:` | `sumar:` | ETIQUETA |
| 9 | `add rdi, rsi` | `add x1, x1, x2` | ARITH_ADD_REG |
| 10 | `mov rax, rdi` | `mov x0, x1` | MOV_REG_REG |
| 11 | `ret` | `ret` | RET_SIMPLE |

---

## 09_llamadas_anidadas.s

Programa x86-64:

```asm
; Llamadas internas sucesivas y anidadas con stack balanceado.
; Resultado esperado en rax: (7 * 2) + 1 = 15.
inicio:
    mov rax, 7
    call duplicar
    call incrementar
    ret

duplicar:
    push rbp
    mov rbp, rsp
    call doblar
    mov rsp, rbp
    pop rbp
    ret

doblar: add rax, rax
    ret

incrementar: add rax, 1
    ret
```

Traducción AArch64:

```asm
inicio:
    mov x0, #7
    str x30, [sp, #-16]!
    bl duplicar
    ldr x30, [sp], #16
    str x30, [sp, #-16]!
    bl incrementar
    ldr x30, [sp], #16
    ret
duplicar:
    str x29, [sp, #-16]!
    mov x29, sp
    str x30, [sp, #-16]!
    bl doblar
    ldr x30, [sp], #16
    mov sp, x29
    ldr x29, [sp], #16
    ret
    doblar: add x0, x0, x0
    ret
    incrementar: add x0, x0, #1
    ret
```

| Línea | x86-64 | AArch64 | Regla |
| ---: | :--- | :--- | :--- |
| 3 | `inicio:` | `inicio:` | ETIQUETA |
| 4 | `mov rax, 7` | `mov x0, #7` | MOV_REG_IMM |
| 5 | `call duplicar` | `str x30, [sp, #-16]!`<br>`bl duplicar`<br>`ldr x30, [sp], #16` | CALL_DIRECT |
| 6 | `call incrementar` | `str x30, [sp, #-16]!`<br>`bl incrementar`<br>`ldr x30, [sp], #16` | CALL_DIRECT |
| 7 | `ret` | `ret` | RET_SIMPLE |
| 9 | `duplicar:` | `duplicar:` | ETIQUETA |
| 10 | `push rbp` | `str x29, [sp, #-16]!` | STACK_PUSH_REG |
| 11 | `mov rbp, rsp` | `mov x29, sp` | MOV_REG_REG |
| 12 | `call doblar` | `str x30, [sp, #-16]!`<br>`bl doblar`<br>`ldr x30, [sp], #16` | CALL_DIRECT |
| 13 | `mov rsp, rbp` | `mov sp, x29` | MOV_REG_REG |
| 14 | `pop rbp` | `ldr x29, [sp], #16` | STACK_POP_REG |
| 15 | `ret` | `ret` | RET_SIMPLE |
| 17 | `doblar: add rax, rax` | `doblar: add x0, x0, x0` | ARITH_ADD_REG |
| 18 | `ret` | `ret` | RET_SIMPLE |
| 20 | `incrementar: add rax, 1` | `incrementar: add x0, x0, #1` | ARITH_ADD_IMM |
| 21 | `ret` | `ret` | RET_SIMPLE |
