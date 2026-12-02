# Base de Conocimiento

Esta es la lista de documentos que el asistente didáctico puede consultar y citar. Lo que no figura aquí no forma parte de sus respuestas. Los requisitos del asistente están en [ASISTENTE_DIDACTICO.md](../ASISTENTE_DIDACTICO.md).

---

## 1. Documentos

### 1.1. Especificaciones, escritas a mano

| Documento | Qué responde |
| :--- | :--- |
| [SINTAXIS_ENTRADA.md](../SINTAXIS_ENTRADA.md) | Qué texto x86-64 se acepta: dialecto, comentarios, etiquetas, literales, operandos de memoria y usos de `rsp`. |
| [INSTRUCCIONES_SOPORTADAS.md](../INSTRUCCIONES_SOPORTADAS.md) | Qué instrucciones y formas se traducen, a qué, cuáles quedan fuera y qué inmediatos y desplazamientos caben en AArch64. |
| [POLITICA_REGISTROS.md](../POLITICA_REGISTROS.md) | Qué registro AArch64 representa a cada registro x86-64 y cuáles quedan reservados. |
| [POLITICA_FLAGS.md](../POLITICA_FLAGS.md) | En qué difieren las flags de las dos arquitecturas, cómo se traducen `cmp` y los saltos, y qué saltos condicionales se rechazan. |
| [ALCANCE_ABI.md](../ALCANCE_ABI.md) | Cómo se traducen `push`, `pop`, `call` y `ret`, qué convención de registros se usa y qué usos de la pila se aceptan. |
| [METRICAS.md](../METRICAS.md) | Qué se midió, con qué pruebas, y qué restricciones conocidas tiene el traductor. |
| [ARCHITECTURE.md](../../ARCHITECTURE.md) | Por qué etapas pasa una traducción y cómo se organiza el código. |
| [ASISTENTE_DIDACTICO.md](../ASISTENTE_DIDACTICO.md) | Qué hace y qué no hace el propio asistente. |

### 1.2. Derivados del núcleo, generados

| Documento | Qué responde |
| :--- | :--- |
| [REGLAS_TRADUCCION.md](REGLAS_TRADUCCION.md) | Qué significa cada identificador de regla, con su explicación, un ejemplo y los registros que intervienen. |
| [DIAGNOSTICOS.md](DIAGNOSTICOS.md) | Qué significa cada código de error, con un programa que lo provoca, el mensaje exacto, su categoría y su sugerencia. |
| [EJEMPLOS.md](EJEMPLOS.md) | Cómo quedan traducidos programas completos, línea por línea. |

---

## 2. Una sola fuente por dato

Los tres documentos generados no se escriben a mano. Un programa ejecuta el traductor sobre ejemplos y escribe lo que éste produce, de modo que una explicación o un mensaje de error no pueden decir una cosa en el código y otra en la documentación.

Para regenerarlos después de cambiar una regla, un diagnóstico o un ejemplo:

```bash
cmake --build build --target conocimiento
```

La prueba `TestBaseConocimiento` vuelve a generarlos en el directorio de construcción y falla si difieren de los guardados. Un cambio en el núcleo que altere una explicación obliga así a actualizar la base.

El generador documenta una regla por cada forma de instrucción de su lista de ejemplos. Al añadir una regla nueva al traductor hay que añadir también su ejemplo; la prueba no detecta una regla que falte.

---

## 3. Lo que queda fuera

- **`README.md`.** Resume lo que ya dicen los documentos anteriores y añade instrucciones de compilación, que no son materia del asistente.
- **Preguntas frecuentes.** No hay un documento de ese tipo: repetiría con otras palabras lo que ya está escrito, y habría que mantener las dos versiones de acuerdo.
- **Las preguntas de evaluación y sus resultados.** `tests/asistente/preguntas_evaluacion.txt` contiene las respuestas esperadas; el asistente no debe poder recuperarlas. [EVALUACION_ASISTENTE.md](../EVALUACION_ASISTENTE.md) comenta esas preguntas una por una, y por el mismo motivo queda fuera.
- **Manuales externos de x86-64 o AArch64.** El asistente explica las decisiones de este traductor, no las arquitecturas en general.
