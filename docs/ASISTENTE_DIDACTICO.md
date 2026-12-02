# Asistente Didáctico Local

Este documento especifica el asistente que responderá preguntas sobre la traducción con un modelo de lenguaje local. **Es una especificación: el asistente todavía no está implementado.** Define qué debe cumplir y cómo se comprobará cada punto.

---

## 1. Propósito y límites

El asistente responde, en español, preguntas sobre el traductor y sobre una traducción concreta: por qué una instrucción se tradujo así, qué significa un diagnóstico o qué admite el subconjunto. Para responder usa dos fuentes y ninguna más:

- la documentación del proyecto, y
- los datos que el traductor ya produjo para la línea consultada: instrucción de origen, instrucciones emitidas, regla aplicada y diagnósticos.

Es un apoyo a la lectura. **No traduce, no corrige programas y no interviene en la salida AArch64**, que sigue saliendo únicamente de las reglas deterministas del núcleo. Las explicaciones básicas de la interfaz gráfica tampoco dependen de él: los globos, la correspondencia entre líneas y los errores con sugerencia funcionan con el asistente apagado.

---

## 2. Requisitos

| Id | Requisito | Cómo se comprueba |
| :--- | :--- | :--- |
| R1 | **Local.** El modelo se ejecuta en el equipo del usuario. | El modelo es un archivo en disco servido por un proceso local. No se configura ninguna dirección remota. |
| R2 | **Sin Internet.** Ninguna consulta sale del equipo. | El servicio del modelo escucha sólo en `127.0.0.1`. El asistente responde con la red desactivada. |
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
| Latencia de una respuesta | Se mide | El umbral aceptable se fija al comparar candidatos, con datos de este equipo. |

Las cifras son un punto de partida. Se revisan con la medición de los modelos candidatos.

---

## 4. Fuera del alcance

- Entrenar un modelo o ajustarlo con datos propios.
- Usar servicios o interfaces de programación externos.
- Que el modelo genere, complete o corrija la traducción.
- Búsqueda por vectores semánticos, mientras la búsqueda léxica sobre una documentación pequeña sea suficiente.
- Conversaciones con memoria entre sesiones, varios usuarios o historial persistente.
