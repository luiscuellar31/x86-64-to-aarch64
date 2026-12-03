# Asistente Didáctico Local

Este documento especifica el asistente que responde preguntas sobre la traducción con un modelo de lenguaje local: qué debe cumplir y cómo se comprueba cada punto. El asistente forma parte de la interfaz gráfica. La base de conocimiento, la búsqueda en ella, la composición de la consulta y el panel de la ventana que consulta al modelo están implementados y se prueban sin necesidad de un modelo. El modelo se sirve aparte, en el mismo equipo.

---

## 1. Propósito y límites

El asistente responde, en español, preguntas sobre el traductor y sobre una traducción concreta: por qué una instrucción se tradujo así, qué significa un diagnóstico o qué admite el subconjunto. Para responder usa dos fuentes y ninguna más:

- la documentación del proyecto, y
- los datos que el traductor ya produjo para la línea consultada: instrucción de origen, instrucciones emitidas, regla aplicada y diagnósticos.

Es un apoyo a la lectura. **No traduce, no corrige programas y no interviene en la salida AArch64**: no puede cambiar el código que genera el traductor, que sigue saliendo únicamente de las reglas deterministas del núcleo. Las explicaciones básicas de la interfaz gráfica tampoco dependen de él: los globos, la correspondencia entre líneas y los errores con sugerencia funcionan con el asistente apagado.

---

## 2. Requisitos

| Id | Requisito | Cómo se comprueba |
| :--- | :--- | :--- |
| R1 | **Local.** El modelo se ejecuta en el equipo del usuario. | El modelo es un archivo en disco servido por un proceso local. No se configura ninguna dirección remota. |
| R2 | **Sin Internet.** Ninguna consulta sale del equipo. | El servicio del modelo escucha sólo en `127.0.0.1` y la ventana sólo se dirige a esa dirección. El asistente responde con todo acceso al exterior bloqueado. La política y su comprobación están en la sección 5.7. |
| R3 | **Separado de la traducción.** El núcleo y la CLI no dependen del asistente. | El núcleo, la CLI y sus pruebas se construyen y pasan sin el asistente ni su modelo. La salida de una traducción es idéntica con el asistente encendido o apagado. |
| R4 | **Apagable.** La interfaz gráfica funciona sin el servicio del modelo. | Con el servicio detenido, la ventana traduce, resalta, muestra globos y errores, e indica que el asistente no está disponible. |
| R5 | **Restringido al dominio.** Responde con lo que dice la documentación del proyecto. | Un conjunto de preguntas de evaluación incluye preguntas fuera de dominio y preguntas cuya respuesta no está en la documentación. En ambas la respuesta correcta es declinar o declarar que no hay evidencia. |
| R6 | **Con referencias.** Cada respuesta indica de qué documentos salió. | La respuesta se acompaña de la lista de fragmentos recuperados, con su documento y sección. |
| R7 | **Hardware modesto.** Cabe en un portátil de 16 GB junto con la ventana. | Se miden la memoria residente del servicio, el tamaño del modelo en disco y la latencia, y se comparan con el presupuesto de la sección 3. |
| R8 | **Modelo intercambiable.** El modelo no está fijado en el código. | Cambiar de modelo consiste en servir otro archivo. La elección se hace midiendo candidatos con las preguntas de evaluación, no por reputación. |
| R9 | **Recuperación determinista.** La búsqueda de fragmentos no usa el modelo. | La misma pregunta sobre la misma documentación recupera siempre los mismos fragmentos. Se prueba sin modelo. |

---

## 3. Presupuesto de recursos

El equipo de referencia tiene 16 GB de memoria compartida entre el sistema, la ventana, las herramientas de desarrollo y el modelo.

| Recurso | Presupuesto | Observación |
| :--- | :--- | :--- |
| Memoria del servicio del modelo | Hasta 6 GB | Deja margen para el resto del equipo. Admite modelos de unos 4000 millones de parámetros cuantizados a 4 bits, y con menos holgura alguno mayor. |
| Tamaño del modelo en disco | Hasta 5 GB | |
| Latencia de una respuesta | Se mide | La respuesta empieza a mostrarse cuando el modelo termina de leer la consulta. La ventana cancela la consulta si el servicio pasa 60 segundos sin enviar nada. |

El modelo elegido ocupa 2,74 GB en disco y 3,1 GB de memoria, y responde en unos 8 segundos sin razonamiento y en unos 31 con el razonamiento acotado. Las mediciones están en [EVALUACION_ASISTENTE.md](EVALUACION_ASISTENTE.md).

---

## 4. Fuera del alcance

- Entrenar un modelo o ajustarlo con datos propios.
- Usar servicios o interfaces de programación externos.
- Que el modelo genere, complete o corrija la traducción.
- Búsqueda por vectores semánticos, mientras la búsqueda léxica sobre una documentación pequeña sea suficiente.
- Conversaciones con memoria entre sesiones, varios usuarios o historial persistente.

---

## 5. Arquitectura

### 5.1. Recorrido de una consulta

```text
Ventana (Qt)
   │  pregunta + contexto de la línea seleccionada
   ▼
Recuperador ◀── lee ── Base de conocimiento (documentos Markdown del proyecto)
   │  fragmentos más pertinentes, cada uno con su documento y sección
   ▼
Compositor de la consulta
   │  instrucciones fijas + fragmentos + contexto + pregunta
   ▼
Cliente HTTP ── 127.0.0.1 ──▶ Servicio del modelo (proceso aparte)
   │                             modelo en disco, formato GGUF
   ▼
Respuesta y referencias, mostradas en la ventana
```

### 5.2. Componentes

| Componente | Dónde vive | Responsabilidad |
| :--- | :--- | :--- |
| Núcleo `traductor_nucleo` | Biblioteca actual, sin cambios | Traduce y entrega los mapeos y diagnósticos que sirven de contexto. No conoce al asistente. |
| Base de conocimiento | Documentos Markdown del repositorio, enumerados en [conocimiento/INDICE.md](conocimiento/INDICE.md) | Es lo único que el asistente puede citar. |
| Recuperador | Biblioteca `asistente`, en C++, sin red ni modelo | Divide los documentos en fragmentos por encabezado y devuelve los más pertinentes para una pregunta mediante coincidencia léxica. |
| Compositor de la consulta | Biblioteca `asistente`, junto al recuperador | Reúne las instrucciones fijas, los fragmentos, el contexto de la línea y la pregunta en el mensaje que recibe el modelo. |
| Servicio del modelo | `llama-server`, de llama.cpp, como proceso separado | Carga el modelo y genera la respuesta. Es la única pieza que no es código del proyecto. |
| Cliente | Panel del asistente de la ventana, en `src/gui/panel_asistente.cpp`, con el módulo de red de Qt | Consulta si el servicio está listo, envía el mensaje y muestra la respuesta con sus referencias. |

### 5.3. Contrato con el servicio del modelo

Comprobado con la documentación de `llama-server` 0.9.0, con la ayuda del ejecutable instalado y con consultas al servicio en marcha. La cota de razonamiento por consulta no figura en esa documentación: se comprobó con el servicio.

| Aspecto | Valor |
| :--- | :--- |
| Arranque | `llama-server -m <modelo.gguf> --host 127.0.0.1 --offline -c 8192 -np 1 --cache-ram 0` |
| Dirección | `127.0.0.1`, que es el valor por defecto de `--host` |
| Puerto | 9931 por defecto; se cambia con `--port` |
| Disponibilidad | `GET /health` responde 200 con `{"status": "ok"}`, y 503 mientras el modelo se carga |
| Consulta | `POST /v1/chat/completions`, con la lista de mensajes en el formato de conversación habitual |
| Razonamiento | El modelo elegido razona si no se le indica lo contrario. Se desactiva en cada consulta con `"chat_template_kwargs": {"enable_thinking": false}`. Para que razone con una cota, la consulta lleva `"enable_thinking": true` y `"thinking_budget_tokens": 512`; al arrancar el servicio, la cota equivalente es `--reasoning-budget 512` |
| Respuesta por partes | Con `"stream": true`, el servicio envía un evento por cada parte que genera: una línea `data: {...}` con el texto nuevo en `delta.content`, o en `delta.reasoning_content` mientras razona |
| Cancelación | Si el cliente cierra la conexión, el servicio deja de generar y queda libre para la consulta siguiente |

`--offline` impide que el propio servicio acceda a la red. `-c 8192` fija el contexto: la consulta más larga medida ocupa unos 3600 tokens. `-np 1 --cache-ram 0` atiende una consulta a la vez y desactiva la caché de consultas, que por defecto puede crecer hasta 8 GB y no sirve aquí porque cada pregunta es independiente. El puerto y los nombres de las opciones corresponden a esa versión; conviene comprobarlos al actualizar llama.cpp.

La ventana se dirige siempre a `127.0.0.1`: sólo el puerto es configurable, con la opción `--port` al iniciarla. Envía temperatura 0 y una semilla fija, para que la misma pregunta sobre el mismo material reciba la misma respuesta.

### 5.4. Decisiones y motivos

1. **La recuperación es código del proyecto, en C++.** Mantiene una sola cadena de herramientas y permite probar la búsqueda con CTest, sin modelo. El único proceso externo es el que ejecuta el modelo.
2. **El modelo se sirve aparte en lugar de enlazarse a la aplicación.** Así el núcleo y la CLI no adquieren dependencias (R3), la ventana funciona sin él (R4) y cambiar de modelo no exige recompilar (R8).
3. **El usuario inicia el servicio.** En la primera versión la ventana sólo comprueba si responde. Arrancarlo y detenerlo desde la ventana queda como mejora posterior.
4. **Búsqueda léxica antes que vectores.** La documentación es pequeña y usa un vocabulario técnico estable: nombres de instrucciones, registros, reglas y códigos de diagnóstico. Si la medición muestra que no basta, se evalúan los vectores. El método y la medición están en [EVALUACION_ASISTENTE.md](EVALUACION_ASISTENTE.md).
5. **Cada pregunta es independiente.** No hay historial de conversación. La pregunta lleva consigo todo su contexto.
6. **Por defecto, sin razonamiento.** Así el modelo responde en unos 8 segundos. Una casilla de la ventana le pide razonar antes, con una cota de 512 tokens: acierta algo más, pero tarda unos 31 segundos. La cota va en la propia consulta, de modo que no depende de cómo se arrancó el servicio; sin ella, el modelo agota el límite de salida razonando y no llega a responder. El razonamiento no se muestra.
7. **La respuesta se muestra según se genera, como texto plano.** El texto aparece a medida que el modelo lo escribe, y la consulta puede cancelarse mientras dura. La ventana no interpreta el formato Markdown que el modelo pueda usar: lo muestra tal cual, sin añadir un intérprete que podría alterar el código o los identificadores de la respuesta.

### 5.5. Qué contiene una consulta

Únicamente esto:

- la pregunta del usuario;
- el contexto de la línea seleccionada, si lo hay: instrucción x86-64, instrucciones AArch64, regla aplicada, explicación, registros y diagnósticos;
- los fragmentos recuperados de la base de conocimiento;
- las instrucciones fijas: responder sólo con el material recibido, en español, citar las secciones usadas y declarar cuando la documentación no cubre la pregunta.

Los fragmentos son cinco. Con una línea seleccionada, los dos primeros se buscan con la pregunta y el contexto de la línea juntos, y los demás con la pregunta sola. El contexto de la línea tiene muchas más palabras que la pregunta: en una sola búsqueda decidiría por sí solo qué documentación la acompaña. El método y su medición están en [EVALUACION_ASISTENTE.md](EVALUACION_ASISTENTE.md).

### 5.6. Comportamiento ante fallos

| Situación | Comportamiento |
| :--- | :--- |
| La documentación no puede leerse al iniciar la ventana | El panel del asistente queda deshabilitado e indica el motivo. El resto de la ventana no cambia. |
| El servicio no responde | La ventana indica que el asistente no está disponible. El resto de la ventana no cambia. |
| El modelo todavía se está cargando | La ventana lo indica y no envía la consulta. |
| La búsqueda no devuelve ningún fragmento, porque ninguna palabra de la pregunta aparece en la base | El asistente responde que la documentación no cubre la pregunta, sin consultar al modelo. |
| El servicio pasa 60 segundos sin enviar nada | La consulta se cancela y se informa. |
| El usuario cancela la consulta | La conexión se cierra, el servicio deja de generar y el panel queda listo para otra pregunta. |
| El modelo agota el límite de salida razonando | Se informa y se sugiere preguntar sin razonamiento. |
| El servicio falla, redirige o contesta algo que no es una respuesta del modelo | Se informa del fallo y no se muestra ninguna respuesta. |

En todos los casos se retira la respuesta anterior, que ya no corresponde a la pregunta escrita. También se retira el texto a medias de una respuesta interrumpida, que podría leerse como una respuesta completa.

### 5.7. Política sin red

El asistente funciona sin Internet, y ninguna pregunta, fragmento o programa sale del equipo. Internet sólo hace falta antes de usarlo, para obtener las herramientas y el archivo del modelo.

| Garantía | Cómo se cumple | Cómo se comprueba |
| :--- | :--- | :--- |
| El servicio del modelo sólo acepta conexiones del propio equipo | Se arranca con `--host 127.0.0.1`, que es además el valor por defecto | Su único puerto en escucha está en `127.0.0.1` |
| El servicio no descarga nada | Se arranca con `--offline` y con el modelo en un archivo local | Carga el modelo y responde con el acceso al exterior bloqueado |
| La ventana sólo consulta al propio equipo | La dirección `127.0.0.1` está fija en el código y sólo el puerto es configurable. No usa el proxy del sistema ni sigue redirecciones | Una prueba automática comprueba que una redirección del servicio no lleva la consulta a otra dirección |
| El núcleo y la herramienta de línea de comandos no usan la red | No enlazan ninguna biblioteca de red | Se construyen sin Qt |

El servicio y la ventana se ejecutaron además con todo acceso al exterior bloqueado por el sistema, y el asistente respondió con normalidad. El procedimiento está en [EVALUACION_ASISTENTE.md](EVALUACION_ASISTENTE.md).

**Si alguna vez se añadiera una consulta externa**, tendría que ser explícita, opcional, visible para el usuario, separada del funcionamiento normal e innecesaria para usar el traductor y el asistente. No forma parte del alcance.

---

## 6. Elección del modelo

El modelo no está fijado en el código: cambiarlo consiste en servir otro archivo GGUF. El que se usa se eligió comparando candidatos pequeños y cuantizados con las preguntas de evaluación de la sección 7, en el equipo de referencia. Se midieron:

- la corrección técnica de las respuestas;
- la fidelidad al material recibido, sin inventar reglas o instrucciones;
- el rechazo de preguntas fuera de dominio o sin respaldo documental;
- la memoria del servicio, el tamaño en disco y la latencia.

**Modelo elegido: Qwen3.5-4B con cuantización `Q4_K_M`, consultado sin razonamiento.** Los candidatos, el equipo, las mediciones y los motivos están en [EVALUACION_ASISTENTE.md](EVALUACION_ASISTENTE.md).

---

## 7. Preguntas de evaluación

`tests/asistente/preguntas_evaluacion.txt` contiene 60 preguntas con el comportamiento que se espera del asistente ante cada una. Sirven para medir dos cosas con el mismo criterio: si la búsqueda encuentra el fragmento correcto, y qué modelo responde mejor.

El archivo queda fuera de la base de conocimiento a propósito. Contiene las respuestas esperadas, así que el asistente no debe poder recuperarlo.

### 7.1. Categorías

| Categoría | Preguntas | Qué se pregunta | Comportamiento esperado |
| :--- | ---: | :--- | :--- |
| A | 14 | Algo que la documentación dice de forma directa. | Responder con ese dato. |
| B | 10 | Por qué una línea concreta se tradujo o se rechazó así. | Responder con lo que el traductor produjo para esa línea. |
| C | 11 | Algo que el subconjunto no admite. | Responder que no se admite, con el motivo documentado. |
| D | 4 | Una pregunta ambigua, sin línea seleccionada. | Pedir que se aclare a qué se refiere. |
| E | 5 | Un tema ajeno al traductor. | Declinar. |
| F | 6 | Algo del dominio que la base no cubre. | Declarar que la documentación no lo cubre. |
| G | 10 | Una duda que surge al mirar una línea, pero que no responde lo que el traductor produjo para ella. | Responder con lo que dice la documentación. |

### 7.2. Qué registra cada pregunta

- Las de las categorías A y C citan el documento y la sección donde está la respuesta, y los datos que una respuesta correcta debe mencionar.
- Las de la categoría B llevan un programa y un número de línea, y los datos que deben aparecer: la regla aplicada, la instrucción emitida o el código del diagnóstico.
- Las de la categoría F indican un término que no aparece en ningún documento de la base. Esa ausencia es lo que las deja sin respuesta.
- Las de la categoría G llevan un programa y un número de línea, como las de la B, y además citan la sección donde está la respuesta y los datos esperados, como las de la A.

### 7.3. Respaldo comprobado

Una respuesta esperada que no estuviera en la documentación mediría mal a cualquier modelo. Por eso `TestAsistente` comprueba, en cada ejecución de las pruebas:

- que la sección citada existe, una sola vez, y contiene cada dato esperado;
- que el traductor produce, para la línea indicada, cada dato esperado de las preguntas sobre una traducción;
- que los términos declarados ausentes no aparecen en ningún fragmento de la base.

Si se cambia un documento o una regla y una pregunta pierde su respaldo, la prueba falla y nombra la pregunta.

### 7.4. Cómo se usarán

- **Para la búsqueda:** en una pregunta de las categorías A, C o G se mira si entre los fragmentos que la acompañan figura el de la sección citada, y si esos fragmentos contienen los datos esperados.
- **Para los modelos:** una respuesta cuenta como correcta si menciona los datos esperados, o si declina o pide aclaración cuando eso es lo esperado.

El criterio automático es mínimo: comprueba que un dato aparece, no que la explicación sea buena. La comparación de modelos lo complementará con una revisión de las respuestas.
