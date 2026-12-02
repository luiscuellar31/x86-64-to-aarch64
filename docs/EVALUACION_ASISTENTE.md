# Evaluación del Asistente Didáctico

Este documento reúne las mediciones hechas sobre el asistente especificado en [ASISTENTE_DIDACTICO.md](ASISTENTE_DIDACTICO.md). Por ahora cubre la búsqueda en la base de conocimiento, que no usa ningún modelo.

No forma parte de la base de conocimiento: comenta las preguntas de evaluación una por una, y el asistente no debe poder recuperar ese material.

---

## 1. Búsqueda en la base de conocimiento

### 1.1. Qué se busca y qué se devuelve

La base se divide en fragmentos, uno por encabezado de cada documento. Ante una pregunta, el recuperador devuelve dos cosas:

- los fragmentos que comparten alguna palabra con la pregunta, ordenados del más al menos pertinente;
- los **términos desconocidos**: palabras de la pregunta que no aparecen en ningún fragmento de la base.

El código está en `src/asistente/recuperador.cpp`. No usa la red ni un modelo, y la misma pregunta sobre la misma base devuelve siempre el mismo resultado: dos fragmentos con igual puntuación conservan el orden que tienen en la base.

### 1.2. Cómo se comparan las palabras

Antes de comparar, la pregunta y los fragmentos pasan por la misma transformación:

1. Se pasan a minúsculas y se quitan los acentos: `Instrucción` y `instruccion` son el mismo término.
2. Se separan por todo lo que no sea letra, dígito o guion bajo. Los identificadores del proyecto quedan enteros: `mov_reg_imm`, `e025`, `x30`.
3. Se descartan las letras sueltas y las palabras vacías del español, como «de», «la» o «que». También las palabras con las que se formula una pregunta («puedo», «cuántos»), que no describen su tema. Un dígito suelto se conserva, porque puede ser el dato: el 8 de `sub rsp, 8`.

No se reducen las palabras a su raíz ni se unifican singular y plural; la sección 1.5 explica por qué.

### 1.3. Cómo se ordenan los fragmentos

Se usa BM25, la fórmula habitual de la búsqueda por palabras. La puntuación de un fragmento es la suma, para cada término de la pregunta que contiene, de dos factores:

```text
rareza(t)     = ln(1 + (N − n + 0,5) / (n + 0,5))
aportación(t) = f · (k + 1) / (f + k · (1 − b + b · L / Lmedia))
```

| Símbolo | Significado |
| :--- | :--- |
| `N` | Fragmentos de la base. |
| `n` | Fragmentos que contienen el término. Cuantos menos, más distingue el término. |
| `f` | Veces que el término aparece en el fragmento. Repetirlo suma cada vez menos. |
| `L`, `Lmedia` | Términos del fragmento y media de la base. Un fragmento largo necesita más repeticiones para puntuar igual. |
| `k`, `b` | 1,5 y 0,75, los valores habituales. No se ajustaron a las preguntas de evaluación. |

Hay una sola decisión propia: los términos de los encabezados de un fragmento cuentan tres veces, porque el título resume de qué trata la sección.

La puntuación sólo sirve para ordenar los fragmentos de una misma pregunta. No es comparable entre preguntas, así que no se usa un umbral de puntuación para decidir si una pregunta tiene respuesta.

### 1.4. Medición

Medición del 2 de diciembre de 2026, sobre una base de 124 fragmentos y con las 25 preguntas de evaluación que citan la sección donde está su respuesta (categorías A y C). Se mira cada pregunta con dos criterios:

- **Sección citada:** el fragmento de esa sección figura entre los recuperados.
- **Datos esperados:** los fragmentos recuperados, juntos, contienen todos los datos que una respuesta correcta debe mencionar. Es el criterio que importa para responder, porque un mismo dato suele estar en más de un documento: una regla aparece en la matriz de instrucciones y también en el documento generado de reglas.

| Fragmentos considerados | Sección citada | Datos esperados |
| :--- | ---: | ---: |
| El primero | 9 de 25 | — |
| Los 3 primeros | 16 de 25 | 21 de 25 |
| Los 5 primeros | 17 de 25 | 23 de 25 |

Con estos resultados, cada pregunta irá acompañada de **cinco fragmentos**. Juntos suman 726 palabras de media y 1556 como máximo.

Para repetir la medición, con una fila por pregunta:

```bash
cmake --build build --target medir_recuperacion
./build/medir_recuperacion .
```

`TestAsistente` fija como mínimo los dos valores de la última fila. Si un cambio en la búsqueda o en un documento hace que una pregunta deje de encontrar su respuesta, la prueba falla.

### 1.5. Variantes medidas

| Variante | Sección citada (1 / 3 / 5) | Datos esperados (3 / 5) | Decisión |
| :--- | :--- | :--- | :--- |
| BM25 sin más | 9 / 16 / 17 | 21 / 23 | Punto de partida. |
| Unificar singular y plural quitando la `s` y la `es` finales | 8 / 13 / 17 | 21 / 23 | Descartada: no acerca ningún dato y deforma palabras que no son plurales («inglés» pasa a «ingl»). |
| Ignorar las palabras con las que se formula la pregunta | 9 / 16 / 17 | 21 / 23 | Adoptada: no cambia el orden, y las preguntas con algún término desconocido bajan de 11 a 7. |

Veinticinco preguntas son pocas para afinar parámetros sin que el resultado dependa de ellas. Por eso sólo se adoptó un cambio justificable sin mirar los números, y se dejaron los parámetros habituales.

### 1.6. Lo que la búsqueda no resuelve

**Dos preguntas no reciben sus datos con cinco fragmentos.** Las dos fallan por la misma causa: la búsqueda compara palabras, no significados.

| Pregunta | Por qué no encuentra la sección |
| :--- | :--- |
| ¿Puedo leer un argumento de la pila con `[rbp + 16]`? | La documentación enuncia la regla como `[rbp + d]`. Nada relaciona `16` con `d`, y la sección no usa la palabra «argumento». |
| ¿El asistente puede cambiar el código AArch64 que genera el traductor? | La documentación dice que el asistente «no interviene en la salida AArch64». Son sinónimos, no las mismas palabras. |

La primera tiene un atenuante en el uso real. Quien pregunta por una línea concreta la tiene seleccionada, y el diagnóstico que el traductor dio para esa línea (`E060`, con su explicación) llega al modelo como contexto, sin pasar por la búsqueda.

**La búsqueda no distingue por sí sola una pregunta sin respuesta.** De las 15 preguntas de evaluación ambiguas, ajenas al traductor o sin cobertura:

| Categoría | Sin ningún fragmento | Con fragmentos |
| :--- | ---: | ---: |
| D: ambiguas | 2 de 4 | 2 de 4 |
| E: ajenas al traductor | 3 de 5 | 2 de 5 |
| F: del dominio, sin cobertura | 0 de 6 | 6 de 6 |

- Si no hay ningún fragmento, el asistente declina sin consultar al modelo. Es el único caso que se resuelve de forma determinista. Ninguna de las 25 preguntas con respuesta se queda sin fragmentos.
- En el resto, la pregunta comparte palabras corrientes con la base («traduce», «registro») y llega al modelo con cinco fragmentos que no la responden. Que el modelo lo reconozca y decline depende de sus instrucciones, y es parte de lo que se medirá al comparar modelos.
- Los términos desconocidos son un indicio, no un veredicto. En las 6 preguntas de la categoría F, el término que las deja sin respuesta figura entre ellos (`syscall`, `x18`, `gcc`). Pero 7 de las 25 preguntas con respuesta también tienen alguno: quien pregunta si puede llamar a `printf` usa una palabra que la base no contiene, y la respuesta está igualmente documentada.

### 1.7. Conclusión

La búsqueda por palabras lleva al modelo los datos esperados en 23 de 25 preguntas, con un material de tamaño reducido y sin dependencias nuevas. Se mantiene como método de recuperación. Los dos fallos son los que una búsqueda por significado, con vectores, podría resolver; se evaluará si la comparación de modelos muestra que las respuestas incorrectas se deben sobre todo a que el fragmento necesario no llegó.
