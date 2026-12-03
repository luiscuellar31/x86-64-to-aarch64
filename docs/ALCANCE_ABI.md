# Alcance de Convención de Llamada (ABI)

Este documento delimita los supuestos de la interfaz binaria de aplicación (ABI) considerados para la traducción entre **x86-64 System V** y **AArch64 AAPCS64**.

**Estado de implementación:** las llamadas internas guardan y restauran `x30` alrededor de cada `bl`. El traductor mantiene su convención interna de registros de 64 bits. El uso de la pila se valida por todos los caminos de ejecución, según la sección 4. La interoperabilidad con funciones externas queda fuera del alcance.

---

## 1. Convención interna de registros y retorno

- **Funciones hoja y llamadas internas:** Se admiten funciones que terminan en `ret`, tanto sin llamadas como con `call` a etiquetas del mismo programa. Las llamadas internas preservan el enlace de retorno según las reglas de la sección 3.
- **Convención de retorno:** El valor de resultado de la función reside en `rax` en x86-64, el cual se corresponde directamente con `x0` en AArch64.
- **Pila / Stack:** Se soportan funciones con o sin marco de pila explícito (*stack frame*), siempre que su uso de la pila cumpla las reglas de la sección 4.

---

## 2. Gestión de pila, prólogo y epílogo

### Alineación estricta de pila en AArch64 (AAPCS64)
- En **x86-64**, la instrucción `push` decrementa `rsp` en 8 bytes y `pop` lo incrementa en 8 bytes.
- En **AArch64**, la arquitectura de hardware impone una verificación estricta de alineación (*SP alignment check*): siempre que el puntero de pila (`sp`) interviene en una instrucción de memoria, su dirección debe ser múltiplo de **16 bytes**. Modificar `sp` en pasos impares de 8 bytes provocaría excepciones por fallo de alineación.

### Reglas de traducción para push y pop
Para preservar deterministamente la alineación a 16 bytes de la ABI sin depender de heurísticas complejas de análisis interprocedimental:
1. `push reg` se traduce a:
   ```asm
   str xReg, [sp, #-16]!
   ```
   (Almacenamiento con pre-indexado y actualización de `sp`, reservando un bloque alineado a 16 bytes).
2. `pop reg` se traduce a:
   ```asm
   ldr xReg, [sp], #16
   ```
   (Carga con post-indexado y actualización de `sp`, liberando el bloque de 16 bytes y restaurando el puntero alineado).

En estas dos reglas, `reg` debe ser un registro general de 64 bits distinto de `rsp`. El stack pointer puede actuar como base de memoria, pero la emisión actual no puede almacenarlo o cargarlo directamente como valor mediante `str`/`ldr`; `push rsp` y `pop rsp` se rechazan con `E014`.

### Prólogo y epílogo estándar con Frame Pointer
La secuencia canónica de establecimiento y liberación de marco de pila:
```asm
push rbp
mov rbp, rsp
...
mov rsp, rbp
pop rbp
ret
```
Se traduce fielmente en AArch64 a:
```asm
str x29, [sp, #-16]!
mov x29, sp
...
mov sp, x29
ldr x29, [sp], #16
ret
```
Donde `rbp` mapea al registro de marco (*frame pointer*) `x29` y `rsp` al puntero de pila `sp`.

---

## 3. Llamadas internas con preservación del enlace de retorno

El traductor soporta llamadas directas a etiquetas definidas en el mismo programa. No se puede llamar a una función externa, por ejemplo de la biblioteca de C: un `call` a una etiqueta que no está en el programa se rechaza con `E040`. Cada `call etiqueta` genera esta secuencia:

```asm
str x30, [sp, #-16]!
bl etiqueta
ldr x30, [sp], #16
```

Se reserva temporalmente un bloque de 16 bytes para el enlace del llamante, se ejecuta la llamada y se recupera el enlace al volver. La secuencia conserva la alineación previa de `sp`; exige una pila inicialmente alineada y que la subrutina restablezca su stack antes de retornar. Se aplica también a llamadas sucesivas y anidadas, sin analizar límites de funciones ni reescribir cada `ret`.

Esta regla cubre funciones internas que trabajan con los registros del subconjunto. El bloque temporal cambia el diseño de la pila frente a la dirección de retorno de 8 bytes de x86-64. Quedan fuera del soporte de llamadas internas los argumentos en pila, la lectura o modificación de la dirección de retorno y los accesos que dependan de ese diseño. El validador rechaza esos accesos con `E060`, según la sección 4.

Una etiqueta que precede a `call` se emite en el guardado de `x30`, para que un salto a esa etiqueta ejecute la secuencia completa. Las tres instrucciones comparten línea de origen, regla `CALL_DIRECT` y explicación; el mapeo registra las tres líneas destino.

1. **Mecanismo de retorno y Link Register (`x30` / `lr`):**
   - En **x86-64**, la instrucción `call` decrementa `rsp` en 8 bytes y empuja automáticamente la dirección de retorno a la pila en memoria (`[rsp - 8]`).
   - En **AArch64**, la instrucción `bl` (*Branch with Link*) escribe la dirección de la siguiente instrucción directamente en el registro de enlace `x30` (`lr`) sin alterar la pila (`sp`).
2. **Diferenciación entre funciones hoja y no hoja:**
   - **Funciones hoja (*leaf functions*):** No invocan otras subrutinas. La dirección de retorno permanece intacta en `x30` durante toda la ejecución de la función y `ret` ejecuta el salto de retorno (`br x30`) sin necesidad de tocar la pila para la dirección de retorno.
   - **Funciones no hoja (*non-leaf functions*):** Si una subrutina invoca a otra mediante `call`/`bl`, la llamada anidada sobreescribirá el valor de `x30`. En este prototipo se preserva antes de cada llamada y se restaura al volver, manteniendo el enlace original disponible para el `ret` de la función.
3. **Paso de parámetros y convención de retorno:**
   - En **System V AMD64**, los primeros seis argumentos enteros se pasan en `rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`, y el valor de retorno en `rax`.
   - En **AAPCS64**, los argumentos se reciben en `x0` a `x7`, y el retorno en `x0`.
   - El mapeo inyectivo del traductor (`rax` → `x0`, `rdi` → `x1`, `rsi` → `x2`, etc.) es una convención interna para código traducido. No adapta los argumentos a una interfaz pública AAPCS64: el primer argumento permanece en `x1`, mientras AAPCS64 utiliza `x0`. La interoperabilidad con funciones externas queda fuera del soporte de llamadas internas.
4. **Clasificación de Registros:**
   - **Volátiles (*caller-saved* / preservados por el llamante):** `x0` a `x15`. Pueden ser modificados libremente por la función invocada.
   - **No volátiles (*callee-saved* / preservados por la función invocada):** `x19` a `x28`. Toda función que los modifique debe preservarlos y restaurarlos antes de retornar.

### Verificación acotada

Las pruebas comparan la emisión exacta de llamadas simples, sucesivas y anidadas, con y sin frame pointer, y comprueban los mapeos de una línea a tres instrucciones. En macOS arm64, CTest ejecuta además `09_llamadas_anidadas.s` desde un wrapper sin argumentos: verifica el resultado 15 en tres invocaciones y aplica un tiempo límite para detectar retornos que no terminan. En otros hosts se conservan las pruebas de traducción, pero esta ejecución nativa no se registra. No constituye una prueba general de equivalencia con x86-64 ni de ABI externa.

---

## 4. Control del uso de la pila

La traducción cambia la distribución de la pila: un `push` ocupa 8 bytes en x86-64 y 16 en AArch64, y cada `call` añade otro bloque de 16 para el enlace. Un programa que dependiera de las posiciones de x86-64 leería otros datos una vez traducido. El validador simula la pila de cada función por todos los caminos de ejecución y rechaza con `E060` lo que no tendría el mismo efecto.

### 4.1. Qué se simula

Una función empieza al inicio del programa, en el destino de un `call` o en una etiqueta que ninguna otra instrucción alcanza. Al entrar, la función no ha puesto nada en la pila. A partir de ahí cada instrucción modifica una lista de bloques:

| Instrucción | Efecto sobre la pila simulada |
| :--- | :--- |
| `push reg` | Añade un registro guardado. |
| `pop reg` | Retira un registro guardado. Si lo que hay en la cima es una reserva, o no hay nada, se rechaza. |
| `sub rsp, N` | Añade una reserva de `N` bytes. |
| `add rsp, N` | Retira una reserva de exactamente `N` bytes que esté en la cima. No sirve para descartar registros guardados. |
| `mov rbp, rsp` | Fija el marco: `rbp` recuerda la cima actual. |
| `mov rsp, rbp` | Descarta todo lo puesto después de fijar el marco. Exige un marco fijado. |
| `call` | No cambia la pila: la subrutina se valida por separado y debe devolverla igual. |
| `ret` | Exige que la función haya retirado todo lo que puso. |

Cuando dos caminos se unen en una etiqueta, ambos deben llegar con la misma lista de bloques y el mismo marco.

### 4.2. Alineación

AArch64 exige que `sp` sea múltiplo de 16 cada vez que se usa para acceder a memoria. Por eso `N` debe ser un múltiplo positivo de 16 en `sub rsp, N` y `add rsp, N`, y no se admite mover `rsp` una cantidad que esté en un registro. `rsp` sólo recibe un valor mediante `mov rsp, rbp`.

`sub rsp, 8` es habitual en x86-64 para realinear la pila antes de una llamada. Traducido no hace falta, porque `sp` ya se mantiene alineado, y se rechaza.

### 4.3. Accesos a memoria

Un acceso sólo se acepta si cae en una zona que ocupa la misma posición en las dos arquitecturas: el espacio reservado con `sub rsp`. Los registros guardados con `push` no cumplen esa condición, porque miden distinto.

| Acceso | Se acepta cuando |
| :--- | :--- |
| `[rbp - d]` | Hay un marco fijado y `d` está entre 8 y los bytes reservados con `sub rsp` inmediatamente después de `mov rbp, rsp`. |
| `[rbp]` | Hay un marco y se fijó después de poner algo en la pila. Con el prólogo canónico es el `rbp` guardado. |
| `[rbp + d]` | Nunca. Por encima del marco están la dirección de retorno y los datos del llamante. |
| `[rsp + d]` | La cima es una reserva y `d + 8` no la sobrepasa; o la cima es un registro guardado y `d` es 0. |
| `[rsp - d]` | Nunca. Queda por debajo de la cima. |

Consecuencias prácticas:

- Las variables locales deben reservarse. AArch64 no garantiza la zona bajo la cima que x86-64 System V permite usar sin reservar.
- En un marco, la reserva va justo después de `mov rbp, rsp`. Un `push` entre ambas desplazaría las locales 8 bytes más en AArch64.
- Una subrutina no puede usar el marco de quien la llama.
- Un argumento pasado en la pila no puede leerse. En x86-64, con el prólogo canónico, el primero estaría en `[rbp + 16]`; traducido, esa posición contiene otra cosa, porque `push` y `call` ocupan 16 bytes en lugar de 8. Los argumentos deben pasarse en registros.

### 4.4. Ejemplo

```asm
; Aceptado
push rbp
mov rbp, rsp
sub rsp, 16
mov [rbp - 8], rdi
mov rax, [rbp - 8]
mov rsp, rbp
pop rbp
ret

; Rechazado con E060: tras dos push, [rsp + 8] es el primer registro
; en x86-64 y relleno del segundo bloque en AArch64
push rax
push rbx
mov rcx, [rsp + 8]
```

### 4.5. Lo que el control no cubre

El valor numérico de `rsp` y `rbp` es una dirección de memoria. Un programa cuyo resultado dependa de comparar o restar esas direcciones, por ejemplo midiendo cuánto bajó `rsp` tras un `push`, obtiene otro resultado en AArch64. El control valida posiciones y balance, no el uso de las direcciones como datos.
