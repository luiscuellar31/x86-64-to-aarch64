# x86-64-to-aarch64

Prototipo de traductor estático de un subconjunto de ensamblador x86-64 textual a ensamblador AArch64 textual con fines didácticos y académicos.

Este proyecto forma parte de una tesina orientada al diseño e implementación de una herramienta limitada, reproducible y evaluable para estudiar la traducción estática entre arquitecturas de conjuntos de instrucciones (ISA).

---

## Objetivo

Diseñar e implementar un traductor determinista de código fuente a código fuente que reciba ensamblador x86-64 simplificado (sintaxis Intel / NASM) y genere código ensamblador AArch64 equivalente dentro de un subconjunto formalmente delimitado, proporcionando metadatos didácticos y diagnósticos estructurados.

---

## Arquitectura

La traducción se realiza mediante reglas explícitas de correspondencia arquitectónica a través del siguiente pipeline desacoplado:

```text
Código x86-64 textual
        ↓
Normalización (comentarios, espacios y líneas vacías)
        ↓
Análisis léxico (tokenización semántica)
        ↓
Análisis sintáctico (AST lineal de instrucciones x86)
        ↓
Validación semántica (verificación de operandos, anchos y registros)
        ↓
Motor de traducción (aplicación de reglas deterministas x86 → AArch64)
        ↓
Representación intermedia destino (IR AArch64)
        ↓
Emisión textual y generación de mapeos pedagógicos
```

---

## Estado actual

El núcleo del traductor se encuentra desacoplado como la biblioteca estática `traductor_nucleo` (`libtraductor_nucleo.a`), consumida por la interfaz de línea de comandos (CLI), la interfaz gráfica opcional y las pruebas automatizadas.

La CLI permite traducir archivos, guardar el resultado y consultar ayuda, versión, explicaciones y representaciones intermedias. El análisis sintáctico exige comas entre operandos, expresiones completas y literales numéricos dentro del rango de `int64_t`.

La interfaz gráfica presenta la entrada x86-64 junto a la salida AArch64, con acciones para traducir, limpiar, cargar la entrada y guardar la salida. Resalta las líneas AArch64 que corresponden a la línea x86-64 del cursor. El panel inferior muestra las explicaciones y los diagnósticos del mismo núcleo.

El validador comprueba registros y accesos a memoria de 64 bits, bases locales `rbp`/`rsp`, usos permitidos de `rsp` y etiquetas con una única definición. Después sigue todos los caminos de ejecución para comprobar las flags que consulta cada salto y el uso de la pila. Las restricciones se detallan en [SINTAXIS_ENTRADA.md](docs/SINTAXIS_ENTRADA.md).

Las pruebas verifican la emisión, los diagnósticos y los mapeos didácticos. Los saltos condicionales sólo se aceptan si consultan las flags de un `cmp` por todos los caminos. Los inmediatos y desplazamientos que la instrucción AArch64 no puede codificar se rechazan. El uso de la pila se simula por todos los caminos y se rechaza el que no tendría el mismo efecto en AArch64: alineación, balance y posición de cada acceso a memoria. La aceptación de un programa y el ensamblado de su salida no demuestran equivalencia funcional para cualquier entrada.

### Capacidades implementadas
- **Modelo de datos semántico:** Soporte de operandos tipados (registros, inmediatos numéricos de 64 bits, etiquetas y memoria local estructurada con base y desplazamiento).
- **Instrucciones soportadas:**
  - Movimiento de datos: `mov reg, reg`, `mov reg, imm`, carga desde stack `mov reg, [rbp - imm]` (`ldr`) y almacenamiento en stack `mov [rbp - imm], reg` (`str`)
  - Gestión de pila: `push reg`, `pop reg`
  - Aritmética básica: `add reg, reg`, `add reg, imm`, `sub reg, reg`, `sub reg, imm`
  - Operaciones lógicas: `and reg, reg`, `and reg, imm`, `or reg, reg`, `or reg, imm`, `xor reg, reg`, `xor reg, imm`
  - Comparación y control de flujo: `cmp reg, reg`, `cmp reg, imm`, `jmp etiqueta`, saltos condicionales con signo (`je`, `jne`, `jl`, `jle`, `jg`, `jge`), llamadas a subrutina `call etiqueta`, retorno `ret` y definiciones de etiquetas (`etiqueta:`)
- **Llamadas a subrutina y registro de enlace:** Traducción de `call etiqueta` a una secuencia que guarda `x30` (`lr`) en un bloque temporal de 16 bytes, ejecuta `bl` y restaura el enlace al volver. Sólo llamadas internas bajo la convención y las restricciones de [ALCANCE_ABI.md](docs/ALCANCE_ABI.md), con un mapeo didáctico para las tres instrucciones destino.
- **Gestión de pila, prólogo y epílogo:** Traducción de `push reg` y `pop reg`, con registro distinto de `rsp`, mediante `str` con pre-indexado (`[sp, #-16]!`) y `ldr` con post-indexado (`[sp], #16`). Estas reglas conservan una alineación previa de 16 bytes y permiten secuencias canónicas de marco de pila (`push rbp; mov rbp, rsp` y `mov rsp, rbp; pop rbp; ret`).
- **Memoria local controlada:** Mapeo de accesos a pila con base `rbp` a `x29` y con base `rsp` a `sp` mediante `ldr` y `str`, respetando el orden arquitectónico de operandos (registro primero en `str`) y rechazando direccionamientos complejos no permitidos. Sólo se aceptan los accesos que caen en espacio reservado con `sub rsp`, cuya posición es la misma en ambas arquitecturas.
- **Traducción de 2 a 3 operandos:** Mapeo automático de la semántica destructiva de x86-64 (`add rax, 5`) a la forma explícita de tres operandos en AArch64 (`add x0, x0, #5`).
- **Diagnósticos estructurados:** Cada error indica además su categoría y una sugerencia; una instrucción fuera del subconjunto dice a qué familia pertenece (AVX, SSE, x87, saltos sin signo, directivas…). Detección de errores con número de línea, códigos tipificados (`E001`, `E014`, `E021`, `E022`, `E023`, `E024`, `E025`, `E030`, `E040`, `E041`, `E042`, `E050`, `E060`) y mensajes descriptivos en español. `E025` identifica un operando que la instrucción AArch64 no puede codificar, `E041` una etiqueta definida más de una vez, `E042` una etiqueta con nombre de registro AArch64 `E050` un salto condicional que no consulta las flags de un `cmp` y `E060` un uso de la pila que no sería equivalente en AArch64.
- **Mapeos didácticos:** Cada instrucción traducida vincula su línea de origen, regla aplicada, explicación técnica del mapeo arquitectónico y los registros x86-64 de sus operandos con su equivalente AArch64.
- **Interfaz de línea de comandos (CLI) estable:** Despachador completo con opciones `--help`, `--version`, `--explain`, `--dump-ir` y salida a archivo mediante `-o <archivo>` o redirección estándar.

---

## Estructura

```text
x86-64-to-aarch64/
├── CMakeLists.txt          # Configuración de compilación y definición de objetivos
├── README.md               # Descripción general y guía de inicio rápido
├── ARCHITECTURE.md         # Documento de arquitectura interna del sistema
├── docs/                   # Especificaciones técnicas y delimitación académica
│   ├── SINTAXIS_ENTRADA.md
│   ├── INSTRUCCIONES_SOPORTADAS.md
│   ├── POLITICA_REGISTROS.md
│   ├── POLITICA_FLAGS.md
│   ├── ALCANCE_ABI.md
│   ├── METRICAS.md
│   ├── ASISTENTE_DIDACTICO.md
│   ├── EVALUACION_ASISTENTE.md
│   └── conocimiento/       # Base de conocimiento del asistente: índice y documentos generados
├── include/                # Encabezados públicos de la biblioteca traductor_nucleo
│   ├── texto.hpp
│   ├── instruccion.hpp
│   ├── normalizador.hpp
│   ├── analizador_lexico.hpp
│   ├── analizador_sintactico.hpp
│   ├── ir_aarch64.hpp
│   ├── tabla_registros.hpp
│   ├── validador.hpp
│   ├── codificacion_aarch64.hpp
│   ├── instrucciones_excluidas.hpp
│   ├── flujo_control.hpp
│   ├── analisis_flags.hpp
│   ├── analisis_pila.hpp
│   ├── traductor.hpp
│   ├── diagnostico.hpp
│   ├── resultado_traduccion.hpp
│   └── opciones_cli.hpp
├── src/                    # Implementación del núcleo y sus interfaces
│   ├── main.cpp            # Punto de entrada de la herramienta de línea de comandos
│   ├── gui/                # Ventana, panel del asistente y punto de entrada de la interfaz gráfica opcional
│   ├── asistente/          # Componentes del asistente didáctico que no usan red ni modelo
│   └── ...                 # Módulos de implementación en C++17
├── tests/                  # Suites de pruebas unitarias y de integración (CTest)
└── examples/               # Corpus de ejemplos en ensamblador
    ├── validos/            # Programas x86-64 válidos
    └── invalidos/          # Casos de prueba para verificar diagnósticos de error
```

---

## Compilación y ejecución

### Requisitos previos
- Compilador de C++ con soporte para **C++17** (ej. Clang, GCC o Apple Clang).
- **CMake** 3.22 o superior.

### Construcción del proyecto
```bash
# Configurar el directorio de construcción
cmake -B build

# Compilar la biblioteca y todos los ejecutables
cmake --build build
```

### Ejecución de las pruebas
```bash
# Ejecutar todas las suites de prueba mediante CTest
ctest --test-dir build --output-on-failure
```

Las pruebas de traducción comparan la salida AArch64 completa con textos esperados escritos explícitamente. Cubren las formas de instrucciones implementadas, el mapeo de registros, las bases y desplazamientos de memoria local, las etiquetas y la preservación del enlace en llamadas internas.

Las pruebas de rechazo cubren AVX, SSE, x87, sintaxis AT&T, tamaños no soportados, direccionamientos complejos, mnemónicos desconocidos y formas de llamada excluidas. Comprueban el código y la línea del diagnóstico, la ausencia de salida parcial y la conservación de un archivo de salida previo al procesar el corpus inválido desde la CLI.

Si el compilador configurado es Clang con interfaz GNU y backend AArch64 disponible, CTest traduce y ensambla cada archivo `.s` de `examples/validos/` para `aarch64-unknown-linux-gnu`. Cada ejemplo tiene una prueba independiente con tiempo límite, que falla ante errores de traducción o del ensamblador. Se generan archivos objeto sin enlazar ni ejecutar código; no hacen falta bibliotecas del destino. CMake informa si estas pruebas no pueden registrarse con el compilador disponible.

El ensamblado comprueba la sintaxis y codificación de los ejemplos del corpus. Estas pruebas no demuestran equivalencia funcional general.

En macOS arm64 se añade una prueba nativa de retornos sucesivos y llamadas anidadas, con tiempo límite. Usa el compilador configurado y el ejemplo `09_llamadas_anidadas.s`; no requiere emulador ni dependencias nuevas.

En ese host, si también se pueden compilar y ejecutar binarios x86-64 mediante Rosetta, se comparan las funciones de `tests/funcionales/` con sus traducciones AArch64. Un arnés común utiliza 16 pares de enteros de 64 bits, incluidos extremos, y repite cada evaluación tres veces. Los casos cubren aritmética, lógica, comparación con signo, un bucle acotado, memoria local con `rbp` y con `rsp`, y llamadas internas. La adaptación de los dos argumentos pertenece al arnés de pruebas; no amplía la ABI del traductor. CMake comprueba la disponibilidad y las ejecuciones tienen tiempo límite.

Estas comparaciones verifican los casos y entradas indicados.

### Registro de métricas

```bash
cmake -S . -B build
cmake --build build --target metricas
```

Este objetivo construye los ejecutables necesarios, mide los programas del corpus y ejecuta las pruebas configuradas. Guarda `CORPUS.md`, `pruebas.xml` (JUnit) y `pruebas.log` dentro de `build/metricas/`. El informe del corpus cuenta instrucciones del AST y de la IR AArch64, excluyendo etiquetas, y conserva los diagnósticos con sus líneas. Si una clasificación del corpus cambia o falla una prueba, el objetivo termina con error. Consulta [METRICAS.md](docs/METRICAS.md) para las definiciones, la medición de referencia y las restricciones semánticas.

### Base de conocimiento

`docs/conocimiento/` reúne lo que el asistente didáctico puede consultar. Su [índice](docs/conocimiento/INDICE.md) enumera los documentos. Tres de ellos se generan ejecutando el traductor sobre ejemplos, para que las reglas, los diagnósticos y las traducciones documentadas sean exactamente los que el núcleo produce:

```bash
cmake --build build --target conocimiento
```

CTest incluye `TestBaseConocimiento`, que falla si esos documentos dejan de coincidir con el núcleo, y `TestAsistente`, que comprueba la división de la base en fragmentos, la búsqueda en ella y que cada una de las 60 preguntas de evaluación tiene respaldo en la documentación o en el traductor.

La búsqueda ordena los fragmentos por las palabras que comparten con la pregunta, sin usar ningún modelo. Para medirla con las preguntas de evaluación:

```bash
cmake --build build --target medir_recuperacion
./build/medir_recuperacion .
```

Para pasar las mismas preguntas por un modelo servido con `llama-server` en el propio equipo, con la interfaz gráfica habilitada:

```bash
cmake --build build --target evaluar_modelo
./build/evaluar_modelo . http://127.0.0.1:9931 no
```

El último argumento es `no` para responder sin razonar, como hace la ventana por defecto, o `acotado` para razonar con la misma cota que su casilla.

El método, la comparación de modelos y el modelo elegido están en [EVALUACION_ASISTENTE.md](docs/EVALUACION_ASISTENTE.md). El asistente está especificado en [ASISTENTE_DIDACTICO.md](docs/ASISTENTE_DIDACTICO.md) y se usa desde la [interfaz gráfica](#interfaz-gráfica-opcional).

### Interfaz gráfica opcional

Requiere Qt 6 con los módulos Widgets y Network. La construcción habitual del núcleo y la CLI continúa funcionando sin Qt. Para habilitar la ventana:

```bash
cmake -S . -B build-gui -DCMAKE_BUILD_TYPE=Debug -DCONSTRUIR_GUI=ON \
  -DCMAKE_PREFIX_PATH="/ruta/al/directorio/de/Qt"
cmake --build build-gui
./build-gui/x86_64_to_aarch64_gui
```

`CMAKE_PREFIX_PATH` debe apuntar al directorio de la instalación que contiene `lib/cmake/Qt6/`; puede omitirse si CMake ya encuentra Qt. La construcción se verificó con Qt 6.11.2 y AppleClang 21 en macOS arm64. Qt debe ser compatible con el SDK instalado: en este entorno, Qt 6.8.3 falló al enlazar por una dependencia de AGL ausente del SDK.

La ventana tiene tres zonas separadas por líneas finas: a la izquierda, el código x86-64 y su traducción, con las explicaciones debajo; a la derecha, el asistente. Su aspecto es plano y neutro, igual en todos los sistemas, y sigue el tema claro u oscuro del equipo. El color tiene un solo significado: azul es x86-64 y verde es AArch64. Lo llevan el punto junto a cada título, las instrucciones de cada panel y el resaltado, de modo que la línea azul del cursor se corresponde con las líneas verdes de su traducción. Los dos paneles de código numeran las líneas, que son las que citan los diagnósticos, y distinguen los comentarios, las etiquetas y la instrucción de cada línea. Esa distinción se hace por la forma del texto; no indica qué acepta el traductor.

La entrada admite edición y carga de archivos UTF-8. **Traducir** llama a `Traductor::traducir`; la salida y el panel inferior son de sólo lectura. **Limpiar** vacía los paneles. **Guardar** escribe únicamente la salida actual mediante `QSaveFile`, que reemplaza el archivo al completar la escritura. Si falla la lectura, se conserva la entrada anterior; si cambia la entrada o se rechaza una traducción, se borra el resultado anterior y se deshabilita Guardar para evitar guardar una salida desactualizada.

Después de traducir, al mover el cursor por la entrada se resaltan la línea x86-64 actual y las líneas AArch64 que le corresponden, y bajo los paneles aparece la regla aplicada con su explicación. Un `call` resalta sus tres instrucciones. Los comentarios y las líneas vacías no tienen correspondencia. Al editar la entrada, el resaltado desaparece junto con la salida.

Al detener el puntero sobre una línea de cualquiera de los dos paneles aparece un globo con la instrucción x86-64, su traducción, la regla aplicada con su explicación y la correspondencia de registros. Si la línea produjo varias instrucciones AArch64, el globo lo indica. Los globos se componen con los mapeos del núcleo y no dependen de ningún servicio adicional.

Si la traducción se rechaza, el panel inferior muestra cada error con su línea, su categoría y una sugerencia, y las líneas con error quedan marcadas en la entrada. Al poner el cursor en una línea marcada, la línea de detalle bajo el código muestra su error y la sugerencia. El globo de una línea marcada repite su diagnóstico.

Cargar y Limpiar conservan el historial de deshacer del editor: se puede recuperar la entrada anterior con Deshacer. La recuperación vuelve a requerir una traducción para generar y guardar la salida correspondiente.

La ventana indica que los programas fuera del subconjunto se rechazan con un diagnóstico. Produce ensamblador textual con el alcance descrito en [METRICAS.md](docs/METRICAS.md). Las explicaciones y los diagnósticos proceden del núcleo; la interfaz no contiene reglas de traducción.

#### Asistente didáctico

El panel **Asistente** responde preguntas sobre el traductor con la documentación del proyecto y un modelo de lenguaje que se ejecuta en el mismo equipo. Es opcional: sin él, la ventana traduce y explica igual. Para usarlo hay que iniciar antes el servicio del modelo con `llama-server`, de llama.cpp, y un modelo en formato GGUF:

```bash
llama-server -m /ruta/al/modelo.gguf --host 127.0.0.1 --offline -c 8192 -np 1 --cache-ram 0
```

El modelo con el que se midió el asistente es Qwen3.5-4B con cuantización `Q4_K_M`; los motivos y las mediciones están en [EVALUACION_ASISTENTE.md](docs/EVALUACION_ASISTENTE.md).

Si el cursor está en una línea traducida o con error, la pregunta se refiere a ella: el modelo recibe la instrucción, su traducción, la regla aplicada, los registros y los diagnósticos, además de los cinco fragmentos de la documentación más pertinentes. Con el cursor en otra línea, la pregunta se responde sólo con la documentación.

El panel tiene forma de conversación: la pregunta se escribe abajo y, al enviarla, pasa arriba en un globo que indica a qué línea se refería. La respuesta aparece debajo según la escribe el modelo, como texto plano, y mientras dura el botón de enviar se convierte en **Cancelar**. Al terminar se listan, numerados y en letra más pequeña, los fragmentos que recibió el modelo, con el archivo y el título de su sección; son los números que el modelo cita en su línea de fuentes. Se muestra un solo intercambio a la vez, porque cada pregunta se responde por separado: el modelo no recibe las anteriores. Si una consulta falla o se cancela, la pregunta vuelve al campo de escritura.

Por defecto el modelo responde sin razonar, en unos 8 segundos. La casilla **Razonar antes de responder** le pide razonar primero, con una cota de 512 tokens: acierta algo más y tarda algo más de medio minuto. El razonamiento no se muestra.

El panel sólo se dirige a `127.0.0.1` y ninguna consulta sale del equipo. Si el servicio no está en marcha, el modelo todavía se está cargando o el servicio pasa 60 segundos sin enviar nada, el panel lo indica y el resto de la ventana no cambia. Si ninguna palabra de la pregunta aparece en la documentación, responde que no la cubre sin consultar al modelo. La respuesta la redacta un modelo pequeño y puede contener errores: conviene compararla con los fragmentos citados.

#### Opciones de la ventana

| Opción | Uso | Valor por defecto |
| :--- | :--- | :--- |
| `-h`, `--help` | Muestra la ayuda y termina. | |
| `--port <número>` | Puerto de `127.0.0.1` donde escucha el servicio del modelo. | 9931, el de `llama-server` |
| `--docs <carpeta>` | Carpeta del proyecto cuya documentación consulta el asistente. | Ver abajo |

Como en la herramienta de línea de comandos, los nombres de las opciones están en inglés y la ayuda y los mensajes, en español.

Sin `--docs`, el asistente usa la carpeta del ejecutable si contiene `docs/conocimiento/INDICE.md`, y si no la carpeta de fuentes con la que se construyó la ventana. Si el ejecutable se lleva a otra carpeta o a otro equipo, la documentación puede ir junto a él: la carpeta `docs/` y `ARCHITECTURE.md`, que son los documentos que enumera el índice.

#### Pruebas de la interfaz

Con `CONSTRUIR_GUI=ON`, CTest añade tres pruebas, que se ejecutan con `QT_QPA_PLATFORM=offscreen`:

- `TestVentanaTraductor` comprueba los paneles, traducción, rechazo, invalidación de resultados, correspondencia entre líneas, globos, presentación de errores, carga y guardado, la numeración y el coloreado del código, y que la ventana sigue funcionando sin servicio del modelo. Genera `ventana_traductor.png` en el directorio de construcción para revisar la distribución visual.
- `TestPanelAsistente` comprueba el panel del asistente contra un servicio falso en `127.0.0.1`, sin ningún modelo: la consulta enviada, la respuesta que llega por partes, la cancelación, el razonamiento opcional, la línea seleccionada y cada fallo del servicio.
- `TestOpcionesVentana` comprueba las opciones de inicio, la ayuda y dónde se busca la documentación.

Los diálogos nativos de selección de archivos requieren comprobación manual.

### Uso de la herramienta CLI

```bash
# Ayuda y opciones disponibles
./build/x86_64_to_aarch64 --help

# Versión de la herramienta
./build/x86_64_to_aarch64 --version

# Demostración con un programa de ejemplo incluido (sin argumentos)
./build/x86_64_to_aarch64

# Traducción directa hacia la salida estándar
./build/x86_64_to_aarch64 examples/validos/01_mov_basico.s

# Traducción con guardado en archivo de salida (-o)
./build/x86_64_to_aarch64 examples/validos/01_mov_basico.s -o salida.s

# Traducción con explicaciones pedagógicas detalladas (--explain)
./build/x86_64_to_aarch64 examples/validos/08_llamadas_funciones.s --explain

# Volcado de la representación intermedia AST e IR (--dump-ir)
./build/x86_64_to_aarch64 examples/validos/08_llamadas_funciones.s --dump-ir
```

---

## Fuera del alcance inicial

Para mantener el proyecto delimitado y defendible académicamente, se excluyen deliberadamente:
- Traducción binaria dinámica o interpretación de binarios ELF/Mach-O.
- Operaciones con registros de 8, 16 o 32 bits (prevención de complejidad por extensión de ceros y escrituras parciales).
- Instrucciones vectoriales o de coma flotante (SSE, AVX, NEON).
- Llamadas al sistema operativo complejas y enlazado dinámico.
- Inferencia no determinista o delegación de traducción a modelos de lenguaje (LLM).

---

## Licencia

Este proyecto se distribuye bajo la licencia Apache License 2.0. Consulta el archivo `LICENSE` para más información.
