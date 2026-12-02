# Diagnósticos

> Documento generado desde el núcleo del traductor con el objetivo `conocimiento` de CMake. No se edita a mano: cada regla, explicación y diagnóstico es lo que el traductor produce.

Un programa rechazado no genera salida AArch64. Cada error indica la línea, un código, el motivo, la categoría del problema y una sugerencia.

---

## E001 — Instruccion fuera del subconjunto

Sugerencia general: use mov, add, sub, and, or, xor, cmp, jmp, je, jne, jl, jle, jg, jge, push, pop, call o ret.

Programa de ejemplo:

```asm
vmovaps ymm0, ymm1
ret
```

Diagnóstico:

```text
linea 1: [E001] ERROR: la instruccion 'vmovaps' no pertenece al subconjunto soportado
    categoria: AVX (SIMD)
    sugerencia: el subconjunto solo traduce operaciones enteras de 64 bits sobre registros generales
```

### Familias de instrucciones excluidas

El diagnóstico de una instrucción fuera del subconjunto nombra su familia y, cuando existe, la forma soportada que la reemplaza.

| Instrucción | Categoría | Sugerencia |
| :--- | :--- | :--- |
| `vmovaps ymm0, ymm1` | AVX (SIMD) | el subconjunto solo traduce operaciones enteras de 64 bits sobre registros generales |
| `movaps xmm0, xmm1` | SSE (coma flotante y SIMD) | el subconjunto solo traduce operaciones enteras de 64 bits sobre registros generales |
| `fld [rbp]` | x87 (coma flotante) | el subconjunto solo traduce operaciones enteras de 64 bits sobre registros generales |
| `ja fin` | Salto sin signo | solo se traducen los saltos con signo je, jne, jl, jle, jg y jge; los saltos sin signo dependen del acarreo, que AArch64 define al reves que x86-64 |
| `jz fin` | Alias de un salto soportado | escriba je en lugar de jz y jne en lugar de jnz |
| `inc rax` | Aritmetica fuera del subconjunto | escriba 'add reg, 1' en lugar de inc y 'sub reg, 1' en lugar de dec |
| `imul rax, rbx` | Aritmetica fuera del subconjunto | la aritmetica y la logica soportadas son add, sub, and, or, xor y cmp |
| `shl rax, 2` | Desplazamiento o rotacion | no hay reglas de traduccion para desplazamientos ni rotaciones |
| `cmovg rax, rbx` | Movimiento condicional | use un salto condicional seguido de mov |
| `global inicio` | Directiva de ensamblador | elimine la directiva: el traductor solo recibe instrucciones y etiquetas |
| `instruccion_inventada rax` | Mnemonico desconocido | revise la ortografia; las instrucciones soportadas son mov, add, sub, and, or, xor, cmp, jmp, je, jne, jl, jle, jg, jge, push, pop, call y ret |

---

## E014 — Forma de operandos no soportada

Sugerencia general: consulte las formas admitidas de la instruccion en docs/INSTRUCCIONES_SOPORTADAS.md.

Programa de ejemplo:

```asm
mov 42, rax
ret
```

Diagnóstico:

```text
linea 1: [E014] ERROR: el destino de 'mov' no puede ser una constante inmediata
    categoria: Forma de operandos no soportada
    sugerencia: consulte las formas admitidas de la instruccion en docs/INSTRUCCIONES_SOPORTADAS.md
```

---

## E021 — Registro no soportado

Sugerencia general: use un registro de 64 bits: rax, rbx, rcx, rdx, rsi, rdi, rbp, rsp o de r8 a r15.

Programa de ejemplo:

```asm
mov eax, 1
ret
```

Diagnóstico:

```text
linea 1: [E021] ERROR: registro 'eax' no soportado en modo solo 64 bits
    categoria: Registro no soportado
    sugerencia: use un registro de 64 bits: rax, rbx, rcx, rdx, rsi, rdi, rbp, rsp o de r8 a r15
```

---

## E022 — Cantidad de operandos

Sugerencia general: quite los operandos que sobran.

Programa de ejemplo:

```asm
add rax, rbx, rcx
ret
```

Diagnóstico:

```text
linea 1: [E022] ERROR: la instruccion 'add' solo admite 2 operandos (destino, fuente)
    categoria: Cantidad de operandos
    sugerencia: quite los operandos que sobran
```

---

## E023 — Cantidad de operandos

Sugerencia general: agregue los operandos que indica el mensaje.

Programa de ejemplo:

```asm
mov rax
ret
```

Diagnóstico:

```text
linea 1: [E023] ERROR: la instruccion 'mov' requiere 2 operandos (destino, fuente)
    categoria: Cantidad de operandos
    sugerencia: agregue los operandos que indica el mensaje
```

---

## E024 — Inmediato invalido

Sugerencia general: escriba el numero en decimal o con prefijo 0x, dentro del rango que admite la instruccion.

Programa de ejemplo:

```asm
mov rax, 99999999999999999999
ret
```

Diagnóstico:

```text
linea 1: [E024] ERROR: literal inmediato invalido o fuera del rango de int64_t
    categoria: Inmediato invalido
    sugerencia: escriba el numero en decimal o con prefijo 0x, dentro del rango que admite la instruccion
```

---

## E025 — Operando no codificable en AArch64

Sugerencia general: use un valor dentro del rango indicado; un inmediato mayor puede cargarse antes en un registro con mov y usarse desde el registro.

Programa de ejemplo:

```asm
add rax, 5000
ret
```

Diagnóstico:

```text
linea 1: [E025] ERROR: el inmediato 5000 no es codificable en 'add' de AArch64: admite de 0 a 4095, o un multiplo de 4096 hasta 16773120, con cualquier signo
    categoria: Operando no codificable en AArch64
    sugerencia: use un valor dentro del rango indicado; un inmediato mayor puede cargarse antes en un registro con mov y usarse desde el registro
```

---

## E030 — Sintaxis

Sugerencia general: use sintaxis Intel: el mnemonico, un espacio y los operandos separados por comas.

Programa de ejemplo:

```asm
add rax 5
ret
```

Diagnóstico:

```text
linea 1: [E030] ERROR: se esperaba un operando completo; revise comas, corchetes y signos
    categoria: Sintaxis
    sugerencia: use sintaxis Intel: el mnemonico, un espacio y los operandos separados por comas
```

---

## E040 — Etiqueta no definida

Sugerencia general: defina la etiqueta en el programa o corrija su nombre; se distinguen mayusculas de minusculas.

Programa de ejemplo:

```asm
jmp destino
ret
```

Diagnóstico:

```text
linea 1: [E040] ERROR: etiqueta de salto 'destino' no definida en el programa
    categoria: Etiqueta no definida
    sugerencia: defina la etiqueta en el programa o corrija su nombre; se distinguen mayusculas de minusculas
```

---

## E041 — Etiqueta duplicada

Sugerencia general: use un nombre distinto para cada etiqueta.

Programa de ejemplo:

```asm
inicio: mov rax, 1
inicio: ret
```

Diagnóstico:

```text
linea 2: [E041] ERROR: etiqueta 'inicio' definida mas de una vez
    categoria: Etiqueta duplicada
    sugerencia: use un nombre distinto para cada etiqueta
```

---

## E042 — Nombre de etiqueta reservado

Sugerencia general: elija un nombre que el ensamblador AArch64 no lea como registro, por ejemplo con un prefijo.

Programa de ejemplo:

```asm
x0:
ret
```

Diagnóstico:

```text
linea 1: [E042] ERROR: etiqueta 'x0' coincide con un nombre de registro AArch64
    categoria: Nombre de etiqueta reservado
    sugerencia: elija un nombre que el ensamblador AArch64 no lea como registro, por ejemplo con un prefijo
```

---

## E050 — Flags

Sugerencia general: compare con cmp justo antes del salto condicional.

Programa de ejemplo:

```asm
bucle:
sub rcx, 1
jne bucle
ret
```

Diagnóstico:

```text
linea 3: [E050] ERROR: el salto 'jne' no consulta las flags de un cmp por todos los caminos; en AArch64 add, sub, and, or y xor no las actualizan
    categoria: Flags
    sugerencia: compare con cmp justo antes del salto condicional
```

---

## E060 — Uso de la pila

Sugerencia general: reserve con 'sub rsp, N' lo que vaya a usar, con N multiplo de 16, y retire cada push con su pop; las reglas estan en docs/ALCANCE_ABI.md.

Programa de ejemplo:

```asm
push rax
push rbx
mov rcx, [rsp + 8]
pop rbx
pop rax
ret
```

Diagnóstico:

```text
linea 3: [E060] ERROR: el acceso [rsp + 8] cruza un registro guardado con push, que ocupa 8 bytes en x86-64 y 16 en AArch64
    categoria: Uso de la pila
    sugerencia: reserve con 'sub rsp, N' lo que vaya a usar, con N multiplo de 16, y retire cada push con su pop; las reglas estan en docs/ALCANCE_ABI.md
```
