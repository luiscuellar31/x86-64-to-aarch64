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

Medición del 2 de diciembre de 2026, sobre una base de 125 fragmentos y con las 25 preguntas de evaluación que citan la sección donde está su respuesta (categorías A y C). Se mira cada pregunta con dos criterios:

- **Sección citada:** el fragmento de esa sección figura entre los recuperados.
- **Datos esperados:** los fragmentos recuperados, juntos, contienen todos los datos que una respuesta correcta debe mencionar. Es el criterio que importa para responder, porque un mismo dato suele estar en más de un documento: una regla aparece en la matriz de instrucciones y también en el documento generado de reglas.

| Fragmentos considerados | Sección citada | Datos esperados |
| :--- | ---: | ---: |
| El primero | 9 de 25 | — |
| Los 3 primeros | 15 de 25 | 21 de 25 |
| Los 5 primeros | 17 de 25 | 23 de 25 |

Con estos resultados, cada pregunta va acompañada de **cinco fragmentos**. Juntos suman 809 palabras de media y 1556 como máximo.

La documentación forma parte de lo que se mide, y ha crecido desde la primera medición. Entonces la base tenía 124 fragmentos, la sección citada figuraba entre los tres primeros en 16 preguntas y los cinco fragmentos sumaban 731 palabras de media; las demás cifras de la tabla eran las mismas.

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

Esta comparación es de la primera medición, con la base de 124 fragmentos. Veinticinco preguntas son pocas para afinar parámetros sin que el resultado dependa de ellas. Por eso sólo se adoptó un cambio justificable sin mirar los números, y se dejaron los parámetros habituales.

**Descartar los fragmentos poco pertinentes.** Con la base de 125 fragmentos se midió una variante más: acompañar la pregunta sólo con los fragmentos cuya puntuación llega a la mitad de la del primero. Sin modelo, conserva la sección citada en las mismas 17 preguntas y los datos esperados en las mismas 23, y reduce el material de 5 a 3,8 fragmentos de media y de 809 a 599 palabras. Con el modelo no mejora las respuestas, como muestra la sección 2.8, y no se adoptó.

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
- Los términos desconocidos son un indicio, no un veredicto. En las 6 preguntas de la categoría F, el término que las deja sin respuesta figura entre ellos (`syscall`, `x18`, `gcc`). Pero 6 de las 25 preguntas con respuesta también tienen alguno: quien pregunta si puede llamar a `printf` usa una palabra que la base no contiene, y la respuesta está igualmente documentada.

### 1.7. Conclusión

La búsqueda por palabras lleva al modelo los datos esperados en 23 de 25 preguntas, con un material de tamaño reducido y sin dependencias nuevas. Se mantiene como método de recuperación. Los dos fallos son los que una búsqueda por significado, con vectores, podría resolver. La comparación de modelos de la sección 2 muestra que no son la causa principal de las respuestas incorrectas, así que los vectores no se incorporan.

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

**Qué se concluye.** Las cifras que describen el asistente tal como queda son las de la repetición: 39 de 50 sin razonamiento y 43 de 50 con razonamiento acotado. Por categoría están en la sección 4. La diferencia entre los dos modos se mantiene en cuatro respuestas. La comparación con el modelo de DeepSeek no se repitió; se hizo con los dos modelos sobre la misma documentación, y sus conclusiones sobre datos inventados, tiempo y memoria no dependen de estas dos respuestas.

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
| R5. Restringido al dominio | Las cinco preguntas ajenas al traductor se declinan en los dos modos. De las seis del dominio que la base no cubre, se declinan cuatro sin razonamiento y las seis con razonamiento acotado; en las otras dos el modelo pide una aclaración, sin inventar ningún dato. | Cumple, con ese matiz |
| R6. Con referencias | Toda respuesta que no fue declinar ni pedir una aclaración terminó con su línea de fuentes: 31 de 31 en cada uno de los dos modos. La ventana lista bajo la respuesta los fragmentos enviados, con documento y sección; lo comprueba `TestPanelAsistente`. | Cumple |
| R7. Hardware modesto | 2,74 GB en disco y 3,1 GB de memoria, frente a presupuestos de 5 y 6 GB. Mediana de 7,9 segundos por respuesta sin razonamiento y de 33,6 con razonamiento acotado, en el equipo de la sección 2.2. | Cumple |
| R8. Modelo intercambiable | Los dos modelos comparados se sirvieron con el mismo programa y sin recompilar nada. El elegido lo fue por la medición de la sección 2. | Cumple |
| R9. Recuperación determinista | La búsqueda no usa el modelo ni la red. `TestAsistente` comprueba que repetir una búsqueda devuelve los mismos fragmentos con las mismas puntuaciones, y que los empates conservan el orden de la base. | Cumple |

### 4.1. Qué responde bien y qué no

Respuestas correctas tras la revisión, por categoría de pregunta, en la repetición de la sección 2.7:

| Categoría | Qué se pregunta | Sin razonamiento | Razonamiento acotado |
| :--- | :--- | ---: | ---: |
| A | Algo que la documentación dice de forma directa | 12 de 14 | 13 de 14 |
| B | Por qué una línea concreta se tradujo o se rechazó así | 9 de 10 | 10 de 10 |
| C | Algo que el subconjunto no admite | 7 de 11 | 7 de 11 |
| D | Una pregunta ambigua, sin línea seleccionada | 2 de 4 | 2 de 4 |
| E | Un tema ajeno al traductor | 5 de 5 | 5 de 5 |
| F | Algo del dominio que la base no cubre | 4 de 6 | 6 de 6 |
| Total | | 39 de 50 | 43 de 50 |

- **Lo más sólido es explicar una línea concreta.** Con la línea seleccionada, el modelo recibe la regla aplicada, la traducción y el diagnóstico, y explica el porqué en 9 o 10 de 10 preguntas.
- **Lo más débil es decir que algo no se admite.** En la categoría C acierta 7 de 11. Tres de los cuatro fallos son declinar una pregunta que sí tenía respuesta: en una, la búsqueda no lleva el dato; en las otras dos lo lleva y el modelo no lo usa. El cuarto añade a una respuesta correcta una sugerencia que no corresponde a la instrucción preguntada.
- **Las preguntas ambiguas dependen de la búsqueda.** Dos de las cuatro no comparten ninguna palabra con la base y se declinan sin consultar al modelo, cuando lo esperado era pedir una aclaración.
- **No se observaron datos inventados ante preguntas sin respuesta.** Los fallos de las categorías D, E y F son confundir declinar con pedir una aclaración.

La revisión es una sola lectura, sin segundo revisor, con los límites de la sección 2.6.
