# Reglas de Traducción

> Documento generado desde el núcleo del traductor con el objetivo `conocimiento` de CMake. No se edita a mano: cada regla, explicación y diagnóstico es lo que el traductor produce.

Cada regla tiene un identificador, que el traductor muestra en sus explicaciones, en el volcado de la representación intermedia y en la interfaz gráfica. Las formas admitidas y sus restricciones están en [INSTRUCCIONES_SOPORTADAS.md](../INSTRUCCIONES_SOPORTADAS.md).

---

## Movimiento de datos

### MOV_REG_REG — `mov reg, reg`

Copia directa de 64 bits entre registros.

| x86-64 | AArch64 |
| :--- | :--- |
| `mov rbx, rax` | `mov x19, x0` |

Registros: `rbx` → `x19`, `rax` → `x0`.

### MOV_REG_IMM — `mov reg, imm`

Carga de constante inmediata en registro de 64 bits.

| x86-64 | AArch64 |
| :--- | :--- |
| `mov rax, 42` | `mov x0, #42` |

Registros: `rax` → `x0`.

### MEM_LOAD_STACK — `mov reg, [rbp - imm]`

Carga de memoria local del stack a registro (ldr) con direccion base x29.

| x86-64 | AArch64 |
| :--- | :--- |
| `mov rax, [rbp - 8]` | `ldr x0, [x29, #-8]` |

Registros: `rax` → `x0`, `rbp` → `x29`.

### MEM_STORE_STACK — `mov [rbp - imm], reg`

Almacenamiento de registro a memoria local del stack (str) con direccion base x29.

| x86-64 | AArch64 |
| :--- | :--- |
| `mov [rbp - 16], rbx` | `str x19, [x29, #-16]` |

Registros: `rbp` → `x29`, `rbx` → `x19`.

---

## Aritmética

### ARITH_ADD_REG — `add reg, reg`

x86-64 usa destino destructivo de 2 operandos; AArch64 requiere tres operandos explicitos (destino, fuente1, fuente2).

| x86-64 | AArch64 |
| :--- | :--- |
| `add rax, rbx` | `add x0, x0, x19` |

Registros: `rax` → `x0`, `rbx` → `x19`.

### ARITH_ADD_IMM — `add reg, imm`

Suma inmediata con tres operandos explicitos en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `add rax, 5` | `add x0, x0, #5` |

Registros: `rax` → `x0`.

### ARITH_SUB_REG — `sub reg, reg`

Resta de registros con tres operandos explicitos en AArch64 (destino = fuente1 - fuente2).

| x86-64 | AArch64 |
| :--- | :--- |
| `sub rax, rbx` | `sub x0, x0, x19` |

Registros: `rax` → `x0`, `rbx` → `x19`.

### ARITH_SUB_IMM — `sub reg, imm`

Resta de constante inmediata con tres operandos explicitos en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `sub rax, 5` | `sub x0, x0, #5` |

Registros: `rax` → `x0`.

---

## Lógica

### LOGIC_AND_REG — `and reg, reg`

Operacion logica AND bit a bit con tres operandos explicitos en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `and rax, rbx` | `and x0, x0, x19` |

Registros: `rax` → `x0`, `rbx` → `x19`.

### LOGIC_AND_IMM — `and reg, imm`

Operacion logica AND bit a bit con constante inmediata en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `and rax, 15` | `and x0, x0, #15` |

Registros: `rax` → `x0`.

### LOGIC_OR_REG — `or reg, reg`

Operacion logica OR inclusiva bit a bit; en AArch64 el mnemonico es 'orr' con tres operandos explicitos.

| x86-64 | AArch64 |
| :--- | :--- |
| `or rax, rbx` | `orr x0, x0, x19` |

Registros: `rax` → `x0`, `rbx` → `x19`.

### LOGIC_OR_IMM — `or reg, imm`

Operacion logica OR inclusiva con constante inmediata; en AArch64 el mnemonico es 'orr'.

| x86-64 | AArch64 |
| :--- | :--- |
| `or rax, 1` | `orr x0, x0, #1` |

Registros: `rax` → `x0`.

### LOGIC_XOR_REG — `xor reg, reg`

Operacion logica XOR (OR exclusiva); en AArch64 el mnemonico es 'eor' con tres operandos explicitos.

| x86-64 | AArch64 |
| :--- | :--- |
| `xor rax, rbx` | `eor x0, x0, x19` |

Registros: `rax` → `x0`, `rbx` → `x19`.

### LOGIC_XOR_IMM — `xor reg, imm`

Operacion logica XOR con constante inmediata; en AArch64 el mnemonico es 'eor'.

| x86-64 | AArch64 |
| :--- | :--- |
| `xor rax, 255` | `eor x0, x0, #255` |

Registros: `rax` → `x0`.

---

## Comparación

### COND_CMP_REG — `cmp reg, reg`

Comparacion entre registros de 64 bits; en AArch64 es un alias de 'subs xzr, xD, xS' que actualiza flags NZCV.

| x86-64 | AArch64 |
| :--- | :--- |
| `cmp rax, rbx` | `cmp x0, x19` |

Registros: `rax` → `x0`, `rbx` → `x19`.

### COND_CMP_IMM — `cmp reg, imm`

Comparacion de registro con constante inmediata; en AArch64 actualiza flags NZCV descartando el resultado.

| x86-64 | AArch64 |
| :--- | :--- |
| `cmp rax, 10` | `cmp x0, #10` |

Registros: `rax` → `x0`.

---

## Saltos

### JUMP_UNCOND — `jmp etiqueta`

Salto incondicional relativo; se traduce a 'b' (branch) en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `jmp fin` | `b fin` |

### JUMP_COND_EQ — `je etiqueta`

Salto condicional por igualdad / cero (ZF=1); se traduce a 'b.eq' en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `je fin` | `b.eq fin` |

### JUMP_COND_NE — `jne etiqueta`

Salto condicional por no igualdad / no cero (ZF=0); se traduce a 'b.ne' en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `jne fin` | `b.ne fin` |

### JUMP_COND_LT — `jl etiqueta`

Salto condicional si menor con signo (SF != OF); se traduce a 'b.lt' en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `jl fin` | `b.lt fin` |

### JUMP_COND_LE — `jle etiqueta`

Salto condicional si menor o igual con signo (ZF=1 o SF != OF); se traduce a 'b.le' en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `jle fin` | `b.le fin` |

### JUMP_COND_GT — `jg etiqueta`

Salto condicional si mayor con signo (ZF=0 y SF == OF); se traduce a 'b.gt' en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `jg fin` | `b.gt fin` |

### JUMP_COND_GE — `jge etiqueta`

Salto condicional si mayor o igual con signo (SF == OF); se traduce a 'b.ge' en AArch64.

| x86-64 | AArch64 |
| :--- | :--- |
| `jge fin` | `b.ge fin` |

---

## Pila

### STACK_PUSH_REG — `push reg`

En AArch64 no existe instruccion 'push'; se traduce a 'str x19, [sp, #-16]!' con pre-indexado para preservar la alineacion de 16 bytes de AAPCS64.

| x86-64 | AArch64 |
| :--- | :--- |
| `push rbx` | `str x19, [sp, #-16]!` |

Registros: `rbx` → `x19`.

### STACK_POP_REG — `pop reg`

En AArch64 no existe instruccion 'pop'; se traduce a 'ldr x19, [sp], #16' con post-indexado restaurando el registro y el puntero de pila alineado.

| x86-64 | AArch64 |
| :--- | :--- |
| `pop rbx` | `ldr x19, [sp], #16` |

Registros: `rbx` → `x19`.

---

## Llamadas y retorno

### CALL_DIRECT — `call etiqueta`

Guarda x30 en un bloque de 16 bytes antes de bl y lo restaura al volver; conserva el retorno del llamante y la alineacion previa de sp.

| x86-64 | AArch64 |
| :--- | :--- |
| `call duplicar` | `str x30, [sp, #-16]!`<br>`bl duplicar`<br>`ldr x30, [sp], #16` |

Una instrucción x86-64 produce 3 instrucciones AArch64.

### RET_SIMPLE — `ret`

Retorno de funcion; en AArch64 bifurca a la direccion guardada en link register (x30/lr).

| x86-64 | AArch64 |
| :--- | :--- |
| `ret` | `ret` |

---

## Etiquetas

### ETIQUETA — `etiqueta:`

Definicion de etiqueta simbolica.

| x86-64 | AArch64 |
| :--- | :--- |
| `inicio:` | `inicio:` |
