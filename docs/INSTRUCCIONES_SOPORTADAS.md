# Matriz de Instrucciones Soportadas

Este documento define la matriz técnica de correspondencia entre el subconjunto de x86-64 y AArch64.

El estado «Soportado» registra formas reconocidas y reglas de emisión implementadas. Tres controles delimitan qué programas se aceptan. El uso de la pila debe tener el mismo efecto en ambas arquitecturas, o se rechaza con `E060` ([alcance ABI](ALCANCE_ABI.md#4-control-del-uso-de-la-pila)). Los inmediatos y desplazamientos que la instrucción AArch64 no puede codificar se rechazan con `E025` (sección 4). Las dependencias de flags también se controlan: un salto condicional que no consulte un `cmp` se rechaza con `E050`, según la [política de flags](POLITICA_FLAGS.md#4-control-de-dependencias-de-flags). Las llamadas internas preservan el enlace de retorno bajo las restricciones descritas en [ALCANCE_ABI.md](ALCANCE_ABI.md).

---

## 1. Alcance de Ancho de Palabra (64 bits)

El traductor opera **únicamente con registros y operaciones enteras de 64 bits**.
- **Soportados:** `rax`, `rbx`, `rcx`, `rdx`, `rsi`, `rdi`, `rbp`, `rsp`, `r8` a `r15`.
- **Excluidos inicialmente:** Subregistros de 32, 16 y 8 bits (`eax`, `ax`, `al`, `ah`, etc.) para evitar complejidad prematura con extensión de ceros (*zero-extension*) y escrituras parciales.
- `rsp` tiene un uso específico como stack pointer: las restricciones por forma se describen en [SINTAXIS_ENTRADA.md](SINTAXIS_ENTRADA.md#8-uso-limitado-de-rsp). La presencia de un registro en la lista no implica que sea válido en cualquier posición.

---

## 2. Formas de instrucciones reconocidas y traducción implementada

| Instrucción x86-64 | Forma | Estado | Modifica flags en x86-64 | Equivalente AArch64 | Notas y Explicación Didáctica |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `mov` | `reg, reg` | Soportado | No | `mov xD, xS` | Copia directa de registro a registro de 64 bits. |
| `mov` | `reg, imm` | Soportado | No | `mov xD, #imm` | Carga de constante inmediata en registro; destino distinto de `rsp`. |
| `mov` | `reg, [rbp - imm]` | Soportado | No | `ldr xD, [x29, #-imm]` | Carga desde memoria local del stack (`ldr`) con base `x29`. El acceso debe caer en espacio reservado. |
| `mov` | `[rbp - imm], reg` | Soportado | No | `str xS, [x29, #-imm]` | Almacenamiento en memoria local del stack (`str`) con base `x29`. En AArch64 `str`, el registro fuente va primero. |
| `add` | `reg, reg` | Soportado | Sí | `add xD, xD, xS` | x86 usa destino destructivo de 2 operandos; AArch64 expresa 3 operandos (`destino, fuente1, fuente2`). |
| `add` | `reg, imm` | Soportado | Sí | `add xD, xD, #imm` | Suma inmediata con destino explícito. |
| `sub` | `reg, reg` | Soportado | Sí | `sub xD, xD, xS` | Resta de registros (`xD = xD - xS`). |
| `sub` | `reg, imm` | Soportado | Sí | `sub xD, xD, #imm` | Resta con valor inmediato. |
| `and` | `reg, reg` | Soportado | Sí | `and xD, xD, xS` | Operación lógica AND a nivel de bits con tres operandos explícitos. |
| `and` | `reg, imm` | Soportado | Sí | `and xD, xD, #imm` | Operación lógica AND con constante inmediata. |
| `or` | `reg, reg` | Soportado | Sí | `orr xD, xD, xS` | Operación lógica OR inclusiva; mnemónico `orr` en AArch64. |
| `or` | `reg, imm` | Soportado | Sí | `orr xD, xD, #imm` | Operación lógica OR inclusiva con inmediato (`orr` en AArch64). |
| `xor` | `reg, reg` | Soportado | Sí | `eor xD, xD, xS` | Operación lógica XOR exclusiva; mnemónico `eor` en AArch64. |
| `xor` | `reg, imm` | Soportado | Sí | `eor xD, xD, #imm` | Operación lógica XOR exclusiva con inmediato (`eor` en AArch64). |
| `cmp` | `reg, reg` | Soportado | Sí | `cmp xD, xS` | Actualiza flags NZCV sin modificar registro destino (alias de `subs xzr, xD, xS`). |
| `cmp` | `reg, imm` | Soportado | Sí | `cmp xD, #imm` | Comparación de registro con inmediato de 64 bits. |
| `jmp` | `etiqueta` | Soportado | No | `b etiqueta` | Salto incondicional relativo (`b` en AArch64). |
| `je` | `etiqueta` | Soportado | No | `b.eq etiqueta` | Salto condicional si igual / cero (condición `ZF = 1`). |
| `jne` | `etiqueta` | Soportado | No | `b.ne etiqueta` | Salto condicional si no igual / no cero (condición `ZF = 0`). |
| `jl` | `etiqueta` | Soportado | No | `b.lt etiqueta` | Salto condicional si menor con signo (condición `SF != OF`). |
| `jle` | `etiqueta` | Soportado | No | `b.le etiqueta` | Salto condicional si menor o igual con signo (`ZF = 1` o `SF != OF`). |
| `jg` | `etiqueta` | Soportado | No | `b.gt etiqueta` | Salto condicional si mayor con signo (`ZF = 0` y `SF == OF`). |
| `jge` | `etiqueta` | Soportado | No | `b.ge etiqueta` | Salto condicional si mayor o igual con signo (`SF == OF`). |
| `call` | `etiqueta` | Soportado | No | `str x30, [sp, #-16]!; bl etiqueta; ldr x30, [sp], #16` | Preserva el enlace del llamante en un bloque temporal de 16 bytes. Sólo llamadas internas con stack restablecido al retornar. |
| `push` | `reg` | Soportado | No | `str xReg, [sp, #-16]!` | Registro distinto de `rsp`; almacenamiento con pre-indexado preservando alineación de 16 bytes. Cada `push` debe retirarse con un `pop` o con `mov rsp, rbp`. |
| `pop` | `reg` | Soportado | No | `ldr xReg, [sp], #16` | Registro distinto de `rsp`; carga con post-indexado restaurando el puntero de pila. |
| `ret` | *(sin operandos)* | Soportado | No | `ret` | Retorno de subrutina (en AArch64 salta a la dirección en `x30`/`lr`). |

La columna «Modifica flags en x86-64» describe sólo la instrucción de origen. En la traducción no ocurre lo mismo: las instrucciones AArch64 emitidas para `add`, `sub`, `and`, `or` y `xor` no actualizan las flags (`NZCV`), y la única que las actualiza es la de `cmp`. Una suma traducida deja las flags como estaban, a diferencia de la suma de x86-64. Por eso un salto condicional debe depender de un `cmp`; el control que lo comprueba está en [POLITICA_FLAGS.md](POLITICA_FLAGS.md).

---

## 3. Instrucciones fuera del subconjunto soportado

Las siguientes instrucciones no tienen reglas de traducción implementadas y se rechazan como no soportadas (`E001`). El diagnóstico nombra la instrucción, indica su familia y propone una alternativa cuando existe, como `add reg, 1` en lugar de `inc`:
- Operaciones aritméticas adicionales (`imul`, `idiv`, `inc`, `dec`, `neg`).
- Operaciones de desplazamiento y rotación (`shl`, `shr`, `sar`).
- Comparaciones y saltos sin signo (`ja`, `jb`, `jae`, `jbe`).
- Desplazamiento condicional (`cmovcc`).
- Coma flotante y operaciones vectoriales (x87, SSE, AVX), junto con sus registros `xmm` y `ymm`: el subconjunto sólo traduce operaciones enteras sobre registros generales.

---

## 4. Límites de codificación de operandos

Una instrucción AArch64 ocupa 32 bits, así que sólo admite ciertos inmediatos y desplazamientos. Un valor fuera de estos límites es correcto en x86-64, pero la instrucción de la regla no puede representarlo: se rechaza con `E025` en lugar de emitir ensamblador que no ensambla.

| Instrucción emitida | Valores admitidos | Ejemplos rechazados |
| :--- | :--- | :--- |
| `mov xD, #imm` | Un bloque de 16 bits en cualquiera de las cuatro posiciones, el complemento de un valor así, o un inmediato lógico. | `0x123456789`, `0x10001` |
| `add`, `sub`, `cmp` con `#imm` | De 0 a 4095, o un múltiplo de 4096 hasta 16773120. Con cualquier signo: el ensamblador emite la operación opuesta para un negativo. | `5000`, `4097` |
| `and`, `orr`, `eor` con `#imm` | Inmediato lógico: un patrón de 2, 4, 8, 16, 32 o 64 bits, repetido hasta llenar los 64, con un único bloque contiguo de unos. | `0`, `-1`, `5` |
| `ldr`, `str` con `[base, #disp]` | De -256 a 255, o un múltiplo de 8 entre 0 y 32760. | `-257`, `257`, `32768` |

Los cuatro límites se contrastaron una vez con el ensamblador integrado de Clang para `aarch64-unknown-linux-gnu`: el validador y el ensamblador coincidieron en los 131 722 casos probados, entre ellos todos los inmediatos lógicos de 64 bits. Ese contraste fue puntual y no forma parte de la suite automatizada; las pruebas de `tests/test_codificacion.cpp` fijan los valores de cada borde.

El control sólo rechaza. No expande un valor grande en varias instrucciones.

En la práctica, el número más grande que se puede sumar, restar o comparar directamente es 4095, o un múltiplo de 4096 hasta 16773120. Para operar con un valor mayor, se carga antes en un registro con `mov` y se usa la forma de registro con registro, siempre que `mov` pueda codificarlo.
