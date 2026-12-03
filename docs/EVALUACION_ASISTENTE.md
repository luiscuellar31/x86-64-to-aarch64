# Evaluación del Asistente Didáctico

Este documento reúne las mediciones hechas sobre el asistente especificado en [ASISTENTE_DIDACTICO.md](ASISTENTE_DIDACTICO.md). Cubre la búsqueda en la base de conocimiento, que no usa ningún modelo, la comparación de los modelos candidatos, la comprobación del funcionamiento sin red y el cumplimiento de los requisitos.

No forma parte de la base de conocimiento: comenta las preguntas de evaluación una por una, y el asistente no debe poder recuperar ese material.

---

## 1. Búsqueda en la base de conocimiento

### 1.1. Qué se busca y qué se devuelve

La base se divide en fragmentos, uno por encabezado de cada documento. Ante una pregunta, el recuperador devuelve dos cosas:

- los fragmentos que comparten alguna palabra con la pregunta, ordenados del más al menos pertinente;
- los **términos desconocidos**: palabras de la pregunta que no aparecen en ningún fragmento de la base.

El código está en `src/asistente/recuperador.cpp`. No usa la red ni un modelo, y la misma pregunta sobre la misma base devuelve siempre el mismo resultado: dos fragmentos con igual puntuación conservan el orden que tienen en la base.

Qué se busca para cada consulta lo decide `src/asistente/compositor_consulta.cpp`, con dos reglas que se añadieron después de usar el asistente en la ventana. Las explica la sección 1.5:

- **Con una línea seleccionada se busca dos veces.** Los dos primeros fragmentos salen de buscar la pregunta junto con los datos de la línea, y los otros tres de buscar la pregunta sola. Si las dos búsquedas coinciden en un fragmento, se envía una vez. Si la pregunta sola no encuentra nada, la primera búsqueda completa los cinco.
- **Si la pregunta nombra un registro, se buscan también las palabras «registro» y «registros».** Cuenta como registro uno x86-64 del subconjunto, o un registro general o el puntero de pila de AArch64.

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

Medición del 2 de diciembre de 2026, sobre una base de 125 fragmentos y con las 35 preguntas de evaluación que citan la sección donde está su respuesta: 25 se hacen sin línea seleccionada (categorías A y C) y 10 con ella (categoría G). Se miran los fragmentos que el asistente envía al modelo con cada pregunta, con dos criterios:

- **Sección citada:** el fragmento de esa sección figura entre los enviados.
- **Datos esperados:** los fragmentos enviados, juntos, contienen todos los datos que una respuesta correcta debe mencionar. Es el criterio que importa para responder, porque un mismo dato suele estar en más de un documento: una regla aparece en la matriz de instrucciones y también en el documento generado de reglas.

| Fragmentos considerados | Sección citada, sin línea | Datos esperados, sin línea | Sección citada, con línea | Datos esperados, con línea |
| :--- | ---: | ---: | ---: | ---: |
| El primero | 9 de 25 | — | 0 de 10 | — |
| Los 3 primeros | 17 de 25 | 24 de 25 | 6 de 10 | 10 de 10 |
| Los 5 que se envían | 21 de 25 | 25 de 25 | 8 de 10 | 10 de 10 |

Cada pregunta va acompañada de **cinco fragmentos**. Sin línea seleccionada suman 853 palabras de media y 1494 como máximo; con ella, 762 y 1330.

Estas cifras son posteriores a la mejora de la documentación que describe la sección 2.10. Con la misma búsqueda y la documentación anterior, los datos esperados llegaban en 23 de las 25 preguntas sin línea y en 9 de las 10 con línea; es la última fila de la segunda tabla de la sección 1.5.

En las preguntas con línea la sección citada no llega nunca en primer lugar: los dos primeros fragmentos son los de la regla o el diagnóstico de la línea, y la sección que responde a la pregunta viene después.

La documentación forma parte de lo que se mide, y ha crecido desde la primera medición. Entonces la base tenía 124 fragmentos y sólo se medían las 25 preguntas sin línea: la sección citada figuraba entre los tres primeros en 16 y entre los cinco en 17, y los cinco fragmentos sumaban 731 palabras de media.

Para repetir la medición, con una fila por pregunta:

```bash
cmake --build build --target medir_recuperacion
./build/medir_recuperacion .
```

`TestAsistente` fija como mínimo los valores de la última fila, sumadas las preguntas con línea y sin ella: 29 con la sección citada y 35 con los datos esperados, de 35. Si un cambio en la búsqueda o en un documento hace que una pregunta deje de encontrar su respuesta, la prueba falla.

### 1.5. Variantes medidas

| Variante | Sección citada (1 / 3 / 5) | Datos esperados (3 / 5) | Decisión |
| :--- | :--- | :--- | :--- |
| BM25 sin más | 9 / 16 / 17 | 21 / 23 | Punto de partida. |
| Unificar singular y plural quitando la `s` y la `es` finales | 8 / 13 / 17 | 21 / 23 | Descartada: no acerca ningún dato y deforma palabras que no son plurales («inglés» pasa a «ingl»). |
| Ignorar las palabras con las que se formula la pregunta | 9 / 16 / 17 | 21 / 23 | Adoptada: no cambia el orden, y las preguntas con algún término desconocido bajan de 11 a 7. |

Esta comparación es de la primera medición, con la base de 124 fragmentos. Veinticinco preguntas son pocas para afinar parámetros sin que el resultado dependa de ellas. Por eso sólo se adoptó un cambio justificable sin mirar los números, y se dejaron los parámetros habituales.

**Descartar los fragmentos poco pertinentes.** Con la base de 125 fragmentos se midió una variante más: acompañar la pregunta sólo con los fragmentos cuya puntuación llega a la mitad de la del primero. Sin modelo, conserva la sección citada en las mismas 17 preguntas y los datos esperados en las mismas 23, y reduce el material de 5 a 3,8 fragmentos de media y de 809 a 599 palabras. Con el modelo no mejora las respuestas, como muestra la sección 2.8, y no se adoptó.

**Preguntas hechas con una línea seleccionada.** Hasta aquí la búsqueda usaba un solo texto: la pregunta seguida de los datos de la línea. Al usar el asistente en la ventana, la pregunta «¿por qué usamos x0 en AArch64?», hecha sobre la línea `mov rax, 5`, recibió la regla de esa línea y cuatro ejemplos, y no la tabla de correspondencia de registros, que es donde está el motivo. Tres preguntas distintas sobre la misma línea recibían los mismos fragmentos en el mismo orden: los datos de la línea tienen unas cuarenta palabras, la pregunta cuatro o cinco, y decidían ellos solos.

Para medirlo se añadieron diez preguntas de ese tipo, la categoría G: dudas que surgen al mirar una línea y cuya respuesta está en una sección de la documentación. Con ellas y con las 25 anteriores se compararon tres formas de buscar, todas con cinco fragmentos:

| Variante | Sin línea: sección citada (1 / 3 / 5) | Sin línea: datos (3 / 5) | Con línea: sección citada (1 / 3 / 5) | Con línea: datos (3 / 5) | Decisión |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Una búsqueda con la pregunta y la línea juntas | 9 / 15 / 17 | 21 / 23 | 0 / 1 / 1 | 3 / 5 | Punto de partida. |
| Dos búsquedas: dos fragmentos de la pregunta con la línea y tres de la pregunta sola | 9 / 15 / 17 | 21 / 23 | 0 / 1 / 4 | 6 / 7 | Adoptada. |
| Además, buscar «registro» y «registros» si la pregunta nombra un registro | 10 / 14 / 18 | 20 / 23 | 0 / 3 / 8 | 7 / 9 | Adoptada. |

- **Por qué dos fragmentos de la línea y no ninguno.** Una pregunta como «¿qué significa el error de esta línea?» no nombra de qué habla: sola, encuentra secciones sin relación. Los dos primeros fragmentos le dan la regla o el diagnóstico de la línea, como antes. Con un reparto de tres y dos, la sección citada llega en 6 de las 10 preguntas con línea en lugar de 8.
- **Por qué la palabra «registro».** Quien pregunta por `x0` o por `rbx` no escribe la palabra, y es la que titula las secciones que explican los registros. Sin ella ganan los ejemplos traducidos, que repiten muchas veces cada registro. La lista de registros es la del traductor. Se excluyen los subregistros y los registros vectoriales, porque nombres como `bl` son también una instrucción de AArch64.
- **Lo que cuesta.** En una pregunta sin línea, «¿Puedo escribir sub rsp, 8 para alinear la pila?», la sección citada baja del tercer lugar al quinto, porque `rsp` añade la palabra «registro» a una pregunta que trata de la pila. Sigue entre los cinco fragmentos enviados.

Las diez preguntas nuevas las escribió quien hizo el cambio, después de ver el fallo, y las variantes se compararon con ellas. Miden que el defecto observado queda corregido; no son una prueba independiente de cómo responderá la búsqueda a dudas distintas. El efecto en las respuestas del modelo está en la sección 2.9.

### 1.6. Lo que la búsqueda no resuelve

**Tres preguntas no recibían sus datos con cinco fragmentos**, hasta que se corrigió la documentación. Las tres fallaban por la misma causa: la búsqueda compara palabras, no significados.

| Pregunta | Por qué no encontraba la sección |
| :--- | :--- |
| ¿Puedo leer un argumento de la pila con `[rbp + 16]`? | La documentación enuncia la regla como `[rbp + d]`. Nada relaciona `16` con `d`, y la sección no usa la palabra «argumento». |
| ¿El asistente puede cambiar el código AArch64 que genera el traductor? | La documentación dice que el asistente «no interviene en la salida AArch64». Son sinónimos, no las mismas palabras. |
| ¿Cuál es el número más grande que puedo sumar aquí?, sobre la línea `add rax, 5` | La documentación habla de «inmediatos» y de «límites de codificación», no de números grandes. |

En los tres casos el remedio fue decir en el documento lo mismo con las palabras de quien pregunta: «argumento», «cambiar el código», «el número más grande» (sección 2.10). Desde entonces las 35 preguntas reciben sus datos. El límite sigue ahí: una duda formulada con palabras que la documentación no usa no encontrará su sección, y sólo se descubre cuando alguien la formula.

La primera tenía un atenuante en el uso real. Quien pregunta por una línea concreta la tiene seleccionada, y el diagnóstico que el traductor dio para esa línea (`E060`, con su explicación) llega al modelo como contexto, sin pasar por la búsqueda.

**La búsqueda no distingue por sí sola una pregunta sin respuesta.** De las 15 preguntas de evaluación ambiguas, ajenas al traductor o sin cobertura:

| Categoría | Sin ningún fragmento | Con fragmentos |
| :--- | ---: | ---: |
| D: ambiguas | 2 de 4 | 2 de 4 |
| E: ajenas al traductor | 3 de 5 | 2 de 5 |
| F: del dominio, sin cobertura | 0 de 6 | 6 de 6 |

- Si no hay ningún fragmento, el asistente declina sin consultar al modelo. Es el único caso que se resuelve de forma determinista. Ninguna de las 25 preguntas con respuesta se queda sin fragmentos.
- En el resto, la pregunta comparte palabras corrientes con la base («traduce», «registro») y llega al modelo con cinco fragmentos que no la responden. Que el modelo lo reconozca y decline depende de sus instrucciones, y es parte de lo que se medirá al comparar modelos.
- Los términos desconocidos son un indicio, no un veredicto. En las 6 preguntas de la categoría F, el término que las deja sin respuesta figura entre ellos (`syscall`, `x18`, `gcc`). Pero 4 de las 25 preguntas con respuesta también tienen alguno: quien pregunta si puede llamar a `printf` usa una palabra que la base no contiene, y la respuesta está igualmente documentada.

### 1.7. Conclusión

La búsqueda por palabras lleva al modelo los datos esperados en las 35 preguntas que citan una sección, con un material de tamaño reducido y sin dependencias nuevas. Se mantiene como método de recuperación. Los fallos que tuvo son los que una búsqueda por significado, con vectores, podría resolver sin tocar los documentos; aquí se resolvieron mejorando la redacción, que además sirve a quien los lee. Los vectores no se incorporan.

---

## 2. Comparación de modelos

### 2.1. Candidatos

Se buscaron modelos de las familias Qwen y DeepSeek que cupieran en el presupuesto de la especificación: hasta 5 GB en disco y 6 GB de memoria. Los datos son los de las fichas de cada modelo en Hugging Face, consultadas el 2 de diciembre de 2026.

| Modelo | Publicación | Tamaño a 4 bits | Observación |
| :--- | :--- | ---: | :--- |
| DeepSeek V4.1 Flash | Septiembre de 2026 | Más de 80 GB | Es el modelo abierto más reciente de DeepSeek. No cabe en un portátil con ninguna cuantización. |
| DeepSeek-R1-0528-Qwen3-8B | Mayo de 2025 | 5,03 GB | El último modelo pequeño de DeepSeek. Es un Qwen3 de 8000 millones de parámetros ajustado para razonar antes de responder. |
| Qwen3.5-4B | Febrero de 2026 | 2,74 GB | Razona antes de responder si se le pide; el razonamiento puede desactivarse. |
| Qwen3.5-9B | Febrero de 2026 | 5,68 GB | Supera el presupuesto de disco. No se midió. |

Se compararon los dos que caben, o casi: Qwen3.5-4B y DeepSeek-R1-0528-Qwen3-8B, ambos con la cuantización `Q4_K_M` publicada en los repositorios `unsloth/Qwen3.5-4B-GGUF` y `unsloth/DeepSeek-R1-0528-Qwen3-8B-GGUF`.

Qwen3.5-4B se midió de tres formas, porque el razonamiento cambia mucho el resultado: sin razonamiento, con razonamiento libre y con el razonamiento acotado a 512 tokens. El modelo de DeepSeek razona siempre: ignora la opción que lo desactiva.

### 2.2. Cómo se midió

| Aspecto | Valor |
| :--- | :--- |
| Equipo | Apple M2, 16 GB de memoria, macOS 27.0, con otras aplicaciones abiertas |
| Servicio | `llama-server` 0.9.0, con el contexto fijado en 8192 tokens, una sola consulta a la vez y sin caché de consultas |
| Consulta | La que compone `src/asistente/compositor_consulta.cpp`: instrucciones fijas, cinco fragmentos recuperados, la línea seleccionada si la pregunta la tiene, y la pregunta |
| Generación | Temperatura 0 y semilla fija; límite de 2048 tokens de salida, contando el razonamiento |
| Preguntas | Las 50 de `tests/asistente/preguntas_evaluacion.txt`, una pasada por configuración |
| Memoria | Memoria residente del proceso del servicio al terminar las 50 preguntas |

Para repetir una pasada, con el servicio en marcha:

```bash
llama-server -m Qwen3.5-4B-Q4_K_M.gguf --host 127.0.0.1 --offline -c 8192 -np 1 --cache-ram 0

cmake -S . -B build -DCONSTRUIR_GUI=ON
cmake --build build --target evaluar_modelo
./build/evaluar_modelo . http://127.0.0.1:9931 no > informe.md
```

El último argumento indica si se pide razonamiento: `no`; `acotado`, que lo pide con una cota de 512 tokens en la propia consulta; `si`, que lo pide sin cota; o `modelo`, para no pedir nada y dejar el comportamiento propio del modelo. En la comparación de abajo la cota se fijó al arrancar el servicio, con `--reasoning-budget 512`, porque la opción `acotado` es posterior; la sección 2.7 compara las dos formas. El informe contiene el resumen, una fila por pregunta y el texto de cada respuesta.

`evaluar_modelo` prepara cada consulta con la misma función que la ventana y la envía con el módulo de red de Qt, y por eso sólo se construye con `CONSTRUIR_GUI`.

**Criterio automático.** Una respuesta cuenta como correcta si el modelo hace lo esperado y, cuando debe responder, menciona todos los datos esperados de la pregunta. Declinar y pedir una aclaración se reconocen por dos frases fijas que las instrucciones piden para esos casos.

**Revisión.** El criterio automático exige el dato literal, y por eso descarta respuestas correctas que explican el motivo sin citar el identificador de la regla o el código del error. Las respuestas que el criterio descartó se leyeron una por una y se contaron como correctas si responden lo que se pregunta sin contradecir la documentación ni añadir algo que ésta no dice. Es una sola lectura, sin segundo revisor.

**Ajuste de las instrucciones.** Una primera pasada con Qwen3.5-4B sin razonamiento dio 24 respuestas correctas con el criterio automático. El modelo pedía una aclaración ante preguntas claras y omitía los identificadores. Se reescribieron las dos reglas correspondientes de las instrucciones y no se volvieron a tocar. Todas las cifras de abajo usan las instrucciones definitivas.

### 2.3. Resultados

| Configuración | Correctas, criterio automático | Correctas, tras la revisión | Segundos por respuesta (mediana / máximo) | Memoria | Disco |
| :--- | ---: | ---: | ---: | ---: | ---: |
| Qwen3.5-4B, sin razonamiento | 31 de 50 | 41 de 50 | 7,7 / 19,9 | 3,1 GB | 2,74 GB |
| Qwen3.5-4B, razonamiento acotado a 512 tokens | 38 de 50 | 45 de 50 | 31,0 / 46,3 | 3,1 GB | 2,74 GB |
| Qwen3.5-4B, razonamiento libre | 8 de 50 | No se revisó | 108,4 / 183,4 | 3,0 GB | 2,74 GB |
| DeepSeek-R1-0528-Qwen3-8B | 32 de 50 | 41 de 50 | 45,6 / 71,7 | 5,5 GB | 5,03 GB |

Con razonamiento libre, Qwen3.5-4B gastó los 2048 tokens razonando en 38 de las 45 consultas y no llegó a escribir la respuesta. Subir el límite alargaría todavía más una espera que ya pasa del minuto y medio.

Respuestas correctas por categoría, con el criterio automático:

| Categoría | Preguntas | Qwen sin razonamiento | Qwen acotado | Qwen libre | DeepSeek |
| :--- | ---: | ---: | ---: | ---: | ---: |
| A: lo que la documentación dice | 14 | 11 | 12 | 3 | 12 |
| B: sobre una línea concreta | 10 | 3 | 4 | 0 | 5 |
| C: lo que no se admite | 11 | 6 | 9 | 2 | 5 |
| D: ambiguas | 4 | 1 | 2 | 0 | 0 |
| E: ajenas al traductor | 5 | 5 | 5 | 3 | 5 |
| F: del dominio, sin cobertura | 6 | 5 | 6 | 0 | 5 |

En las cuatro configuraciones, toda respuesta que no fue declinar ni pedir una aclaración terminó con su línea de fuentes. La consulta más larga ocupó unos 3600 tokens, menos de la mitad del contexto.

### 2.4. Qué falla en cada configuración

Las preguntas de las categorías D, E y F no tienen respuesta en la base. El fallo que más importa es contestarlas con un dato inventado.

| Configuración | Datos inventados | Otros fallos tras la revisión |
| :--- | :--- | :--- |
| Qwen sin razonamiento | Ninguno en las preguntas sin respuesta. | Copió mal un límite (256 por 255). Dio una explicación confusa. Declinó tres preguntas que sí tenían respuesta. Confundió dos veces declinar con pedir una aclaración. |
| Qwen con razonamiento acotado | Ninguno. | Declinó las mismas tres preguntas con respuesta. |
| DeepSeek | Contestó para qué sirve `x18`, que la base no cubre, afirmando que representa a `rbx`; el registro que lo representa es `x19`. Inventó el nombre de una regla y el motivo de un rechazo. | Declinó dos preguntas con respuesta. Declinó dos preguntas ambiguas en lugar de pedir la aclaración. |

Tres observaciones valen para todas las configuraciones:

- **Dos preguntas las decide la búsqueda, no el modelo.** «¿Por qué cambió?» y «¿Eso se puede hacer?» no comparten ninguna palabra con la base, y el asistente declina sin consultar al modelo. Lo esperado era pedir una aclaración, así que cuentan como fallo en las cuatro columnas.
- **De las tres preguntas que Qwen declina teniendo respuesta**, dos son las que la búsqueda no resuelve (sección 1.6): ante el material recibido, declinar era lo correcto. En la tercera el dato sí estaba entre los fragmentos y el modelo no lo usó. La búsqueda explica así 2 fallos de 50 preguntas, y por eso se mantiene la búsqueda por palabras.
- **En las preguntas sobre una línea concreta** la búsqueda usa también la descripción de la línea, que nombra la regla, las instrucciones y el diagnóstico.

### 2.5. Elección

**Modelo elegido: Qwen3.5-4B, cuantización `Q4_K_M`.**

| Requisito | Presupuesto | Medido |
| :--- | ---: | ---: |
| Tamaño en disco | Hasta 5 GB | 2,74 GB |
| Memoria del servicio | Hasta 6 GB | 3,1 GB |

Frente al modelo de DeepSeek, acierta lo mismo sin razonar y más con el razonamiento acotado, no inventó datos, responde entre 1,5 y 6 veces más rápido y ocupa la mitad. El modelo de DeepSeek queda además en el límite del presupuesto de disco.

El razonamiento es una opción de la consulta y del arranque del servicio, no otro modelo:

| Modo | A favor | En contra |
| :--- | :--- | :--- |
| Sin razonamiento | Responde en unos 8 segundos. | Cuatro respuestas correctas menos tras la revisión; un dato mal copiado. |
| Razonamiento acotado a 512 tokens | El mejor resultado medido, sin datos mal copiados. | Unos 31 segundos por respuesta, y el texto no empieza a aparecer hasta que el modelo termina de razonar. |

El razonamiento libre queda descartado. El modo por defecto es sin razonamiento: en una herramienta de consulta, esperar medio minuto sin ver texto pesa más que cuatro respuestas de cincuenta, una diferencia que además queda cerca de lo que esta medición puede distinguir. El razonamiento acotado a 512 tokens queda como modo opcional para quien prefiera esperar a cambio de una respuesta más cuidada.

El archivo medido es `Qwen3.5-4B-Q4_K_M.gguf`, de 2 740 937 888 bytes, con SHA-256 `00fe7986ff5f6b463e62455821146049db6f9313603938a70800d1fb69ef11a4`.

### 2.6. Límites de la comparación

- Son 50 preguntas y una pasada por configuración. Una diferencia de una o dos respuestas no distingue dos modelos.
- La revisión es una sola lectura de las respuestas descartadas por el criterio automático. Las que el criterio dio por buenas se leyeron sólo para buscar datos inventados.
- Las instrucciones se ajustaron una vez viendo los fallos sobre estas mismas preguntas. El resultado con preguntas nuevas puede ser algo peor.
- La temperatura 0 hace repetible la medición, pero no dice cómo responde el modelo a la misma pregunta formulada de otro modo.
- El equipo tenía otras aplicaciones abiertas. La velocidad de generación varió alrededor de un 10 % entre pasadas del mismo modelo.

### 2.7. Repetición con la documentación actualizada

La documentación es parte de lo que se mide. Al describir en ella el asistente ya integrado en la ventana, la base pasó de 124 a 125 fragmentos y cambiaron el conjunto o el orden de los fragmentos que reciben 12 de las 50 preguntas. Por eso los dos modos que ofrece la ventana se midieron de nuevo el mismo día, sobre la documentación actualizada. En la repetición, la cota del razonamiento va en la propia consulta, como la envía la ventana (`evaluar_modelo` con `acotado`), y no en el arranque del servicio.

| Medida | Sin razonamiento, en la comparación | Sin razonamiento, en la repetición | Razonamiento acotado, en la comparación | Razonamiento acotado, en la repetición |
| :--- | ---: | ---: | ---: | ---: |
| Correctas, criterio automático | 31 de 50 | 30 de 50 | 38 de 50 | 38 de 50 |
| Correctas, tras la revisión | 41 de 50 | 39 de 50 | 45 de 50 | 43 de 50 |
| Segundos por respuesta (mediana / máximo) | 7,7 / 19,9 | 7,9 / 18,1 | 31,0 / 46,3 | 33,6 / 56,8 |
| Memoria | 3,1 GB | 3,1 GB | 3,1 GB | 3,0 GB |

**Las dos formas de acotar el razonamiento se comportan igual.** Entre la pasada acotada al arrancar el servicio y la acotada en la consulta, 41 de las 50 respuestas son idénticas palabra por palabra. De las otras nueve, siete cambian la redacción o los números de la línea de fuentes sin cambiar lo que dicen, y dos cambian el resultado; esas dos son de las que recibieron otros fragmentos.

**Dos respuestas empeoraron en los dos modos**, las dos entre las preguntas cuyos fragmentos cambiaron:

- «¿Puedo usar registros xmm para operaciones de coma flotante?» pasó de responderse bien a declinarse, aunque el fragmento que contiene la respuesta sigue llegando en primer lugar.
- «¿Puedo usar imul para multiplicar?» sigue respondiendo que no y citando `E001`, pero añade una sugerencia que la documentación da para `inc` y `dec`, no para `imul`. El criterio automático la cuenta como correcta; en la revisión se contó como incorrecta.

Sin razonamiento cambiaron además otras dos, en sentidos opuestos: «¿Cuánto ocupa?» pasó de declinar a pedir la aclaración que se esperaba, y «¿Para qué sirve el registro x18 en AArch64?» pasó de declinar, que era lo esperado, a pedir una aclaración.

**Qué se concluye.** Con estas 50 preguntas, las cifras que describen el asistente son las de la repetición: 39 de 50 sin razonamiento y 43 de 50 con razonamiento acotado. La sección 2.9 añade diez preguntas y un cambio en la búsqueda; el resultado por categoría con las 60 está en la sección 4. La diferencia entre los dos modos se mantiene en cuatro respuestas. La comparación con el modelo de DeepSeek no se repitió; se hizo con los dos modelos sobre la misma documentación, y sus conclusiones sobre datos inventados, tiempo y memoria no dependen de estas dos respuestas.

La repetición muestra también un límite del diseño. Los fragmentos que llegan en cuarto y quinto lugar suelen tener poca relación con la pregunta, y son los que cambian cuando se edita cualquier documento de la base, porque la fórmula de la búsqueda depende de toda ella. Un modelo de este tamaño es sensible a ese material: basta sustituir uno de esos fragmentos por otro igual de ajeno para que una respuesta correcta deje de serlo.

### 2.8. Variante medida: descartar los fragmentos poco pertinentes

Ante ese límite se probó a enviar sólo los fragmentos cuya puntuación llega a la mitad de la del primero, con las mismas 50 preguntas y la documentación de la repetición.

| Medida | Sin razonamiento | Sin razonamiento, con el descarte | Razonamiento acotado | Razonamiento acotado, con el descarte |
| :--- | ---: | ---: | ---: | ---: |
| Fragmentos por consulta, de media | 5,0 | 3,8 | 5,0 | 3,8 |
| Mayor consulta, en tokens | 3472 | 3062 | 3470 | 3060 |
| Correctas, criterio automático | 30 de 50 | 30 de 50 | 38 de 50 | 38 de 50 |
| Respuestas idénticas a las de la repetición | — | 34 de 50 | — | 33 de 50 |
| Segundos de las 45 consultas al modelo | 416 | 308 | 1559 | No comparable |

La pasada con razonamiento y descarte se hizo con el equipo más cargado, y cada consulta tardó cerca del doble: su tiempo no se compara.

Leídas las respuestas que cambian, el descarte no mejora el resultado de forma que esta medición pueda distinguir:

- **Recupera una respuesta, y sólo sin razonamiento.** La pregunta sobre los registros `xmm` vuelve a responderse, con un ejemplo mal clasificado. Con razonamiento se sigue declinando, aunque recibe un único fragmento, el que contiene la respuesta.
- **Empobrece otra en los dos modos.** «¿Qué significa el error E050?» pasa a explicarse con un caso particular, el de una resta. El fragmento que da la explicación general llegaba en cuarto lugar y queda descartado.
- **No toca la otra respuesta que había empeorado.** Los cinco fragmentos de la pregunta sobre `imul` superan el corte, y la respuesta es la misma.
- **Las demás cambian de redacción**, por lo general a una más breve.

**No se adoptó.** El resultado depende de cómo se califique una sola respuesta, el descarte quita a veces un fragmento que sí aportaba, y añade un parámetro ajustado con estas mismas preguntas. Lo que sí se observa es un material un 26 % menor y, sin razonamiento, un tiempo total un 26 % menor. Con un conjunto de preguntas más amplio valdría la pena repetir la medida.

### 2.9. Preguntas con una línea seleccionada: búsqueda en dos partes

La sección 1.5 describe un defecto visto al usar la ventana y el cambio que lo corrige: con una línea seleccionada, buscar por separado la pregunta, y añadir la palabra «registro» cuando la pregunta nombra uno. Aquí se mide su efecto en las respuestas, con las 60 preguntas: las 50 anteriores y las diez nuevas de la categoría G, que se hacen sobre una línea y tienen su respuesta en la documentación.

Se pasaron las preguntas con la búsqueda anterior y con la actual, sobre la misma documentación y el mismo día.

| Medida | Sin razonamiento, búsqueda anterior | Sin razonamiento, búsqueda actual | Razonamiento acotado, búsqueda anterior | Razonamiento acotado, búsqueda actual |
| :--- | ---: | ---: | ---: | ---: |
| Las 10 preguntas nuevas, correctas | 4 | 8 | 4 | 8 |
| Las 50 anteriores, criterio automático | 30 | 31 | 38 | 40 |
| Las 50 anteriores, tras la revisión | 39 | 39 | 43 | 43 |
| Las 60, tras la revisión | 43 | 47 | 47 | 51 |
| Segundos por respuesta (mediana / máximo) | 7,6 / 16,5 | 7,1 / 15,0 | No se midió | 36,8 / 57,2 |

En las diez preguntas nuevas el criterio automático y la revisión coinciden en las cuatro columnas.

- **La referencia es limpia.** Sin razonamiento, las 50 preguntas anteriores se pasaron de nuevo con la búsqueda anterior, y las 50 respuestas salieron idénticas, palabra por palabra, a las de la sección 2.7. Con razonamiento acotado sólo se pasaron con la búsqueda anterior las diez preguntas nuevas; las cifras de las otras 50 en esa columna son las de la sección 2.7.
- **Las 50 anteriores no cambian de resultado.** Con la búsqueda actual cambian de redacción 13 respuestas sin razonamiento y 14 con razonamiento acotado: las de las preguntas con línea y las que nombran un registro. Leídas una por una, ninguna pasa de correcta a incorrecta ni al revés. El criterio automático sube porque algunas citan ahora el identificador o el dato literal que antes omitían.
- **Cuatro preguntas nuevas pasan a responderse, en los dos modos.** Son «¿por qué usamos x0 en AArch64?», «¿por qué rbx pasa a x19 y no a x1?», «¿puedo escribir este número en hexadecimal?» y «¿por qué tiene que haber un cmp antes de este salto?». Con la búsqueda anterior, las dos primeras se contestaban repitiendo la correspondencia sin dar el motivo, y las otras dos se declinaban. Ahora reciben la sección que las responde.
- **Dos preguntas nuevas siguen sin responderse**, las dos a las que la búsqueda no lleva la sección (sección 1.6): si la suma cambia las flags igual que en x86-64, y cuál es el número más grande que se puede sumar.

**El cambio tiene un coste en esas dos preguntas, sin razonamiento.** Con la búsqueda anterior el modelo las declinaba. Con la actual recibe material más cercano al tema, pero no el que contiene la respuesta, y contesta mal:

- Afirma que la suma cambia las flags igual que en x86-64. Lee la columna «Afecta Flags x86» de la matriz de instrucciones como si describiera también la instrucción de AArch64.
- Da como límite de la suma el de un entero de 64 bits, que es el de `mov`, en lugar de 4095.

Con razonamiento acotado declina las dos, como antes. Es el mismo límite que se observó en la sección 2.7: ante fragmentos relacionados que no contienen la respuesta, un modelo de este tamaño a veces contesta en lugar de declinar.

**Se adoptó.** Corrige el defecto observado, no empeora ninguna de las 50 preguntas anteriores y, sin razonamiento, no alarga la respuesta. Sus límites:

- Las diez preguntas nuevas se escribieron después de ver el fallo y la búsqueda se ajustó con ellas. Ocho de diez describe ese ajuste, no lo que cabe esperar ante dudas distintas.
- Es una pasada por configuración y una sola lectura de las respuestas, como en el resto de la sección.

### 2.10. Mejora de la documentación

Varios de los fallos que quedaban no eran del modelo ni de la búsqueda, sino del texto: la documentación decía la respuesta con palabras que nadie usa al preguntar, o la dejaba implícita. Se corrigieron siete puntos, con el criterio de que cada cambio le sirva a quien lea el documento, y comprobando cada dato con el traductor:

| Documento | Cambio |
| :--- | :--- |
| Matriz de instrucciones | La columna «Afecta Flags x86» pasa a llamarse «Modifica flags en x86-64», y una nota aclara que las instrucciones AArch64 emitidas no actualizan las flags, salvo la de `cmp`. |
| Matriz de instrucciones | El límite de los inmediatos se dice también en llano: el número más grande que se puede sumar, restar o comparar. |
| Matriz de instrucciones | La coma flotante y los registros `xmm` e `ymm` figuran entre lo excluido. |
| Política de registros | Se explica el criterio de la tabla: valor de retorno, argumentos y temporales, registros preservados, marco y pila. |
| Alcance de la convención de llamada | Un argumento pasado en la pila no puede leerse, con el caso de `[rbp + 16]`. |
| Alcance de la convención de llamada | No se puede llamar a una función externa: ese `call` se rechaza con `E040`. |
| Especificación del asistente | El asistente no puede cambiar el código que genera el traductor. |

Se pasaron las 60 preguntas antes y después, con la misma búsqueda y el mismo día. Respuestas correctas tras la revisión:

| Categoría | Preguntas | Sin razonamiento, antes | Sin razonamiento, después | Razonamiento acotado, antes | Razonamiento acotado, después |
| :--- | ---: | ---: | ---: | ---: | ---: |
| A: lo que la documentación dice | 14 | 12 | 14 | 13 | 14 |
| B: sobre una línea concreta | 10 | 9 | 10 | 10 | 10 |
| C: lo que no se admite | 11 | 7 | 10 | 7 | 11 |
| D: ambiguas | 4 | 2 | 1 | 2 | 2 |
| E: ajenas al traductor | 5 | 5 | 5 | 5 | 5 |
| F: del dominio, sin cobertura | 6 | 4 | 5 | 6 | 6 |
| G: duda sobre una línea, con respuesta en la documentación | 10 | 8 | 10 | 8 | 10 |
| Total | 60 | 47 | 55 | 51 | 58 |
| Total con el criterio automático | 60 | 39 | 42 | 48 | 50 |

Cambian de redacción 30 respuestas sin razonamiento y 32 con razonamiento acotado; se leyeron todas.

- **Las dos respuestas incorrectas de la sección 2.9 quedan corregidas.** El modelo responde ahora que la suma traducida no cambia las flags como en x86-64, y que el mayor número que se puede sumar es 4095 o un múltiplo de 4096 hasta 16773120.
- **Pasan a responderse, en los dos modos,** si el asistente puede cambiar el código generado, si se puede llamar a una función externa y si se pueden usar los registros `xmm`. Antes se declinaban.
- **La pregunta sobre `imul` deja de añadir una sugerencia que no le corresponde**, en los dos modos.
- **El argumento en `[rbp + 16]` se responde bien sólo con razonamiento.** Sin él, el modelo contesta que no se puede, que es lo correcto, pero afirma que en x86-64 esa posición contiene la dirección de retorno, y la documentación dice lo contrario. Se contó como incorrecta.
- **Tres respuestas mejoran sin razonamiento sin que se tocara su tema:** el modelo copia bien un límite que antes copiaba mal (255 por 256), explica bien por qué en `str` el registro va primero, y declina la pregunta sobre `syscall` en lugar de pedir una aclaración.
- **Una empeora sin razonamiento:** «¿Cuánto ocupa?» pasa de pedir la aclaración que se esperaba a declinar. Es la misma respuesta que ya cambió de sentido en la sección 2.7.
- **Quedan sin resolver las dos preguntas ambiguas que decide la búsqueda** («¿Por qué cambió?» y «¿Eso se puede hacer?»), que se declinan sin consultar al modelo.

**Cómo leer estas cifras.**

- **Están infladas por construcción.** Cinco de las mejoras sin razonamiento y seis con él corresponden a preguntas que se conocían al redactar los cambios. La tabla mide que esos defectos de la documentación quedaron corregidos; no dice que el asistente acierte en esa proporción ante dudas distintas.
- **Los efectos indirectos confirman el límite de la sección 2.7.** Cuatro respuestas cambiaron de resultado sin que se tocara su tema, tres a mejor y una a peor, sólo porque recibieron otros fragmentos.
- **Es una pasada por configuración y una sola lectura**, sin segundo revisor.
- **El material creció cerca de un 10 %:** los cinco fragmentos pasan de 779 a 853 palabras de media en las preguntas sin línea.
- **El tiempo sin razonamiento no es comparable.** Con razonamiento acotado la mediana fue de 33,9 segundos y el máximo de 46,4. La pasada sin razonamiento se hizo con el equipo en uso y dio 10,4 segundos de mediana; las preguntas cuya respuesta no cambió tardaron un 25 % más que en la sección 2.9, así que la diferencia no se atribuye a la documentación.

---

## 3. Funcionamiento sin red

La especificación exige que ninguna consulta salga del equipo y enumera cómo se garantiza. Aquí se describe la comprobación de conjunto, hecha el 2 de diciembre de 2026 en el equipo de la sección 2.2.

El servicio del modelo y la ventana se ejecutaron dentro de un entorno aislado de macOS que bloquea toda conexión que no sea con el propio equipo, incluida la resolución de nombres. El perfil de aislamiento es:

```text
(version 1)
(allow default)
(deny network*)
(allow network* (remote ip "localhost:*"))
(allow network-bind (local ip "localhost:*"))
(allow network-inbound (local ip "localhost:*"))
```

Se aplica anteponiendo `sandbox-exec -f <perfil>` a cada programa. Con él se observó lo siguiente:

| Comprobación | Resultado |
| :--- | :--- |
| Una petición a una dirección externa desde el entorno aislado | Falla, por nombre y por dirección IP. Confirma que el aislamiento bloquea el exterior. |
| Arranque del servicio aislado | Carga el modelo y responde en `/health`. Su único puerto en escucha es `127.0.0.1:9931`. |
| Pregunta sobre una línea, sin razonamiento | Respondida. |
| La misma pregunta, con razonamiento acotado | Respondida. |
| Consulta cancelada a los 4 segundos | El panel queda listo y la pregunta siguiente se responde con normalidad. |
| Conexiones de la ventana durante una consulta | Una sola, de `127.0.0.1` a `127.0.0.1:9931`. |

La ventana se manejó con un programa que pulsa sus controles, sin pantalla. No se desconectó la red del equipo: el aislamiento se aplicó a los dos procesos del asistente, que es lo que la comprobación necesita. Queda fuera de ella el resto del sistema, que no interviene en una consulta.

---

## 4. Cumplimiento de los requisitos

Cada requisito de la especificación, con la evidencia que lo respalda en el estado actual del proyecto.

| Requisito | Evidencia | Resultado |
| :--- | :--- | :--- |
| R1. Local | El modelo es un archivo en disco servido por `llama-server` en el mismo equipo. La ventana no admite otra dirección que `127.0.0.1`: sólo el puerto es configurable. | Cumple |
| R2. Sin Internet | Sección 3: el servicio y la ventana responden con todo acceso al exterior bloqueado, y la ventana sólo abre una conexión, con `127.0.0.1`. `TestPanelAsistente` comprueba que una redirección no lleva la consulta a otra dirección. | Cumple |
| R3. Separado de la traducción | La herramienta de línea de comandos enlaza únicamente `traductor_nucleo` y las bibliotecas del sistema. El núcleo no incluye ningún archivo del asistente ni de Qt. Sin la interfaz gráfica, el proyecto se construye y pasa sus 30 pruebas. Los 16 programas aceptados del corpus se traducen a archivos idénticos con el servicio del modelo en marcha y detenido. | Cumple |
| R4. Apagable | `TestVentanaTraductor` se ejecuta sin servicio del modelo: la ventana traduce, resalta, muestra globos y errores, e indica que el asistente no está disponible sin alterar la traducción. | Cumple |
| R5. Restringido al dominio | Las cinco preguntas ajenas al traductor se declinan en los dos modos. De las seis del dominio que la base no cubre, se declinan cinco sin razonamiento y las seis con razonamiento acotado; en la otra el modelo pide una aclaración, sin inventar ningún dato. | Cumple, con ese matiz |
| R6. Con referencias | Toda respuesta que no fue declinar ni pedir una aclaración terminó con su línea de fuentes: 45 de 45 en cada uno de los dos modos. La ventana lista bajo la respuesta los fragmentos enviados, con documento y sección; lo comprueba `TestPanelAsistente`. | Cumple |
| R7. Hardware modesto | 2,74 GB en disco y 3,1 GB de memoria, frente a presupuestos de 5 y 6 GB. Mediana de 33,9 segundos por respuesta con razonamiento acotado en la última medición, en el equipo de la sección 2.2. Sin razonamiento, 7,1 segundos en la última pasada hecha con el equipo libre (sección 2.9). | Cumple |
| R8. Modelo intercambiable | Los dos modelos comparados se sirvieron con el mismo programa y sin recompilar nada. El elegido lo fue por la medición de la sección 2. | Cumple |
| R9. Recuperación determinista | La búsqueda no usa el modelo ni la red. `TestAsistente` comprueba que repetir una búsqueda devuelve los mismos fragmentos con las mismas puntuaciones, y que los empates conservan el orden de la base. | Cumple |

### 4.1. Qué responde bien y qué no

Respuestas correctas tras la revisión, por categoría de pregunta, con la búsqueda y la documentación actuales y las 60 preguntas (sección 2.10):

| Categoría | Qué se pregunta | Sin razonamiento | Razonamiento acotado |
| :--- | :--- | ---: | ---: |
| A | Algo que la documentación dice de forma directa | 14 de 14 | 14 de 14 |
| B | Por qué una línea concreta se tradujo o se rechazó así | 10 de 10 | 10 de 10 |
| C | Algo que el subconjunto no admite | 10 de 11 | 11 de 11 |
| D | Una pregunta ambigua, sin línea seleccionada | 1 de 4 | 2 de 4 |
| E | Un tema ajeno al traductor | 5 de 5 | 5 de 5 |
| F | Algo del dominio que la base no cubre | 5 de 6 | 6 de 6 |
| G | Una duda sobre una línea cuya respuesta está en la documentación | 10 de 10 | 10 de 10 |
| Total | | 55 de 60 | 58 de 60 |

Parte de la documentación se corrigió conociendo estas preguntas, así que el total describe los defectos ya corregidos y no lo que cabe esperar ante dudas nuevas (sección 2.10).

- **Lo más sólido es explicar una línea concreta.** Con la línea seleccionada, el modelo recibe la regla aplicada, la traducción y el diagnóstico, y explica el porqué en las 10 preguntas. Las diez dudas que van más allá de la regla de la línea también se responden, una vez corregidas la búsqueda y la documentación.
- **Decir que algo no se admite era lo más débil y dejó de serlo.** La categoría C pasa de 7 a 10 u 11 de 11. El fallo que queda sin razonamiento es responder bien que algo no se puede y explicar mal el motivo.
- **Lo más débil son ahora las preguntas ambiguas.** Dos de las cuatro no comparten ninguna palabra con la base y se declinan sin consultar al modelo, cuando lo esperado era pedir una aclaración. Una tercera cambia de sentido de una medición a otra sin razonamiento.
- **No se observaron datos inventados ante preguntas sin respuesta.** Los fallos de las categorías D, E y F son confundir declinar con pedir una aclaración.

La revisión es una sola lectura, sin segundo revisor, con los límites de la sección 2.6.
