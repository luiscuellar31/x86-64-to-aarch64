# Arquitectura del Proyecto

Este documento describe la estructura del traductor `x86-64-to-aarch64`, cómo se procesa el código ensamblador paso a paso y las convenciones para colaborar en el repositorio.

---

## 1. Visión General

El proyecto es un traductor estático de código fuente a código fuente desarrollado en C++17. Su objetivo es tomar un subconjunto simplificado de ensamblador x86-64 (sintaxis Intel/NASM) y generar código equivalente en ensamblador AArch64 mediante reglas deterministas de correspondencia arquitectónica.

---

## 2. Flujo de Traducción

El procesamiento de una instrucción sigue una secuencia lineal y desacoplada:

1. **Normalización:** Quita los comentarios, los espacios de los extremos y las líneas vacías, conservando los números de línea originales. No altera mayúsculas ni separadores.
2. **Análisis léxico y sintáctico:** Reconoce mnemónicos y registros sin distinguir mayúsculas, identifica operandos (registros, inmediatos, etiquetas, memoria) y construye el AST lineal en memoria (`Instruccion`, `Operando`).
3. **Validación semántica:** Verifica que la combinación y cantidad de operandos sean válidas dentro del subconjunto soportado y que las etiquetas referenciadas existan. Después sigue los caminos de ejecución del programa para comprobar que cada salto condicional consulte las flags de un `cmp` y que el uso de la pila tenga el mismo efecto en AArch64.
4. **Motor de traducción:** Aplica el mapeo de registros y la transformación semántica correspondiente de x86-64 hacia una secuencia de `InstruccionAArch64`. `Traductor::traducirInstruccion` devuelve esa secuencia completa; cada llamada interna contiene guardado de `x30`, `bl` y restauración del enlace.
5. **Emisión de código y pedagogía:** Genera el ensamblador AArch64 final, vinculando mapeos didácticos deterministas y diagnósticos estructurados. Cada diagnóstico lleva una categoría y una sugerencia; el de una instrucción fuera del subconjunto nombra la familia a la que pertenece.
6. **Despacho CLI y opciones:** El módulo `AnalizadorCLI` procesa los argumentos de ejecución (`--help`, `--version`, `--explain`, `--dump-ir`, `-o`), canalizando la salida a consola o archivos.

Cada instrucción de origen conserva un único `MapeoTraduccion`, que registra todas sus líneas destino y los registros de sus operandos con su equivalente AArch64. Las etiquetas acompañantes se conservan en la primera instrucción de la secuencia. La IR destino y las explicaciones incluyen también las operaciones de preservación del enlace, de modo que CLI, interfaz gráfica y pruebas consuman la misma transformación.

La ventana opcional `VentanaTraductor`, en `src/gui/`, usa Qt Widgets y llama directamente a `Traductor::traducir`. Muestra el código generado, las explicaciones formateadas y los diagnósticos de `ResultadoTraduccion`. Con los mapeos de ese mismo resultado resalta las líneas AArch64 que corresponden a la línea x86-64 del cursor y muestra la regla aplicada. Un globo por línea, en cualquiera de los dos paneles, presenta la instrucción, su traducción, la regla y la correspondencia de registros. Ante un rechazo marca las líneas con error y muestra los diagnósticos con la categoría y la sugerencia que les asigna el núcleo. Conserva la carga y el guardado en la interfaz, y descarta la salida anterior cuando cambia la entrada. Qt se enlaza únicamente con los ejecutables gráficos; `traductor_nucleo` permanece independiente de esa biblioteca.

El asistente didáctico local responde preguntas con un modelo de lenguaje ejecutado en el propio equipo y está especificado en [ASISTENTE_DIDACTICO.md](docs/ASISTENTE_DIDACTICO.md). El panel `PanelAsistente` de la ventana recibe la línea del cursor, prepara la consulta con la biblioteca `asistente` y la envía con Qt Network al servicio del modelo, un proceso aparte que escucha en `127.0.0.1`. Su diseño lo mantiene fuera del núcleo: la traducción no depende de él, y la ventana funciona con el servicio apagado.

---

## 3. Estructura del Repositorio

A medida que el proyecto avance, los archivos se organizan de la siguiente manera:

- `src/`: Código fuente del núcleo del traductor y punto de entrada.
- `src/gui/`: Ventana de doble panel, panel del asistente, opciones de inicio y punto de entrada gráfico opcional.
- `src/asistente/`: Biblioteca `asistente`. Divide la base de conocimiento en fragmentos, busca los más pertinentes para una pregunta, describe la línea consultada con el resultado de su traducción y compone la consulta que recibe el modelo. No usa la red. Depende del núcleo; el núcleo no depende de ella.
- `include/`: Encabezados públicos y definiciones de estructuras de datos.
- `docs/`: Especificaciones técnicas (sintaxis permitida, tablas de registros y reglas por instrucción).
- `docs/conocimiento/`: Base de conocimiento del asistente didáctico. Su índice enumera los documentos; los de reglas, diagnósticos y ejemplos se generan desde el núcleo.
- `examples/`: Archivos `.s` o `.asm` de prueba, divididos en casos válidos e inválidos.
- `tests/`: Pruebas automatizadas para validar el comportamiento del pipeline.

---

## 4. Convenciones de Código

Para mantener el código simple, uniforme y fácil de seguir:

- **Legibilidad ante todo:** Priorizamos código claro, directo y modular. Si una función requiere varias líneas explícitas en lugar de una expresión condensada o un truco sintáctico difícil de leer, preferimos las líneas explícitas.
- **Idioma:** Todo el código interno, variables, comentarios y nombres de archivos se escriben en español, manteniendo términos técnicos universales (`opcode`, `register`, `immediate`, `stack`).
- **Nomenclatura:**
  - Archivos de código: `snake_case` (ej. `analizador_lexico.cpp`, `instruccion.hpp`).
  - Documentos (`.md`): Mayúsculas / `SCREAMING_SNAKE_CASE` (ej. `README.md`, `ARCHITECTURE.md`, `SINTAXIS_ENTRADA.md`).
  - Variables y funciones: `camelCase` (ej. `registroDestino`, `analizarLinea`).
  - Clases, estructuras y enums: `PascalCase` (ej. `Instruccion`, `TipoOperando`).
  - Constantes: `SCREAMING_SNAKE_CASE` (ej. `MAX_OPERANDOS`).

---

## 5. Compilación

El proyecto utiliza CMake (versión mínima 3.22):

```bash
# Configuración inicial
cmake -S . -B build

# Compilar
cmake --build build

# Ejecutar
./build/x86_64_to_aarch64
```
