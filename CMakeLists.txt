# Version minima de CMake requerida
cmake_minimum_required(VERSION 3.22)

# Una biblioteca estatica que llega a un ejecutable por dos caminos se enlaza una sola vez.
# Sin esto, el enlazador de Apple avisa de la repeticion. La politica existe desde CMake 3.29.
if(POLICY CMP0156)
    cmake_policy(SET CMP0156 NEW)
endif()

# Nombre del proyecto, lenguaje y version. Es la unica definicion: --version la recibe desde aqui.
project(x86_64_to_aarch64 LANGUAGES CXX VERSION 1.0.0)

# Estandar de C++17 requerido
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Advertencias utiles del compilador para asegurar calidad de codigo
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# -----------------------------------------------------------------------------
# Biblioteca estática con el núcleo del traductor
# -----------------------------------------------------------------------------
add_library(traductor_nucleo STATIC
    src/texto.cpp
    src/instruccion.cpp
    src/normalizador.cpp
    src/tabla_registros.cpp
    src/analizador_lexico.cpp
    src/analizador_sintactico.cpp
    src/ir_aarch64.cpp
    src/diagnostico.cpp
    src/resultado_traduccion.cpp
    src/codificacion_aarch64.cpp
    src/instrucciones_excluidas.cpp
    src/flujo_control.cpp
    src/analisis_flags.cpp
    src/analisis_pila.cpp
    src/validador.cpp
    src/traductor.cpp
    src/opciones_cli.cpp
)

target_include_directories(traductor_nucleo PUBLIC
    include
)

target_compile_definitions(traductor_nucleo PRIVATE
    VERSION_TRADUCTOR="${PROJECT_VERSION}"
)

# -----------------------------------------------------------------------------
# Asistente didáctico: componentes sin red ni modelo. No forma parte de
# traductor_nucleo, y el núcleo no depende de esta biblioteca.
# -----------------------------------------------------------------------------
add_library(asistente STATIC
    src/asistente/base_conocimiento.cpp
    src/asistente/compositor_consulta.cpp
    src/asistente/contexto_de_linea.cpp
    src/asistente/recuperador.cpp
)

target_include_directories(asistente PUBLIC
    src/asistente
)
# El asistente lee el resultado de una traduccion. El nucleo no depende del asistente.
target_link_libraries(asistente PUBLIC traductor_nucleo)

# -----------------------------------------------------------------------------
# Interfaz de línea de comandos (CLI)
# -----------------------------------------------------------------------------
add_executable(x86_64_to_aarch64
    src/main.cpp
)

target_link_libraries(x86_64_to_aarch64 PRIVATE
    traductor_nucleo
)

# -----------------------------------------------------------------------------
# Pruebas automatizadas (todas consumen traductor_nucleo)
# -----------------------------------------------------------------------------
enable_testing()

# Las suites comprueban con assert, que Release elimina al definir NDEBUG.
# Sin esta opcion una prueba pasaria en Release sin comprobar nada.
function(conservar_assert nombreObjetivo)
    if(MSVC)
        target_compile_options(${nombreObjetivo} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${nombreObjetivo} PRIVATE -UNDEBUG)
    endif()
endfunction()

# Registra una suite de tests/<nombreObjetivo>.cpp: ejecutable, enlace con el nucleo y prueba de CTest.
function(agregar_prueba nombreObjetivo nombrePrueba)
    add_executable(${nombreObjetivo} tests/${nombreObjetivo}.cpp)
    target_link_libraries(${nombreObjetivo} PRIVATE traductor_nucleo)
    conservar_assert(${nombreObjetivo})
    add_test(NAME ${nombrePrueba} COMMAND ${nombreObjetivo})
    # El objetivo de metricas depende de todas las suites registradas.
    set(objetivosPrueba ${objetivosPrueba} ${nombreObjetivo} PARENT_SCOPE)
endfunction()

agregar_prueba(test_normalizador TestNormalizador)
agregar_prueba(test_analizador_lexico TestAnalizadorLexico)
agregar_prueba(test_analizador_sintactico TestAnalizadorSintactico)
agregar_prueba(test_ir TestIR)
agregar_prueba(test_diagnostico TestDiagnostico)
agregar_prueba(test_resultado_traduccion TestResultadoTraduccion)
agregar_prueba(test_validador TestValidador)
agregar_prueba(test_traductor TestTraductor)
agregar_prueba(test_codificacion TestCodificacion)
agregar_prueba(test_analisis_pila TestAnalisisPila)
agregar_prueba(test_cli TestCLI)
target_compile_definitions(test_cli PRIVATE
    DIRECTORIO_EJEMPLOS_INVALIDOS="${CMAKE_CURRENT_SOURCE_DIR}/examples/invalidos"
)

# Comprueba la base de conocimiento, la busqueda y las preguntas de evaluacion del asistente.
agregar_prueba(test_asistente TestAsistente)
target_sources(test_asistente PRIVATE
    tests/asistente/calificacion_respuesta.cpp
    tests/asistente/medicion_recuperacion.cpp
    tests/asistente/preguntas_evaluacion.cpp
)
target_include_directories(test_asistente PRIVATE tests/asistente)
target_link_libraries(test_asistente PRIVATE asistente)
target_compile_definitions(test_asistente PRIVATE
    RAIZ_PROYECTO="${CMAKE_CURRENT_SOURCE_DIR}"
)

# Comprobar el corpus en AArch64 sin depender de la arquitectura del host.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND
   NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(destinoEnsamblado "aarch64-unknown-linux-gnu")
    set(carpetaComprobacion "${CMAKE_CURRENT_BINARY_DIR}/comprobar_ensamblador_aarch64")
    file(MAKE_DIRECTORY "${carpetaComprobacion}")
    file(WRITE "${carpetaComprobacion}/entrada.s" "    mov x0, #1\n    ret\n")
    execute_process(
        COMMAND "${CMAKE_CXX_COMPILER}" -fintegrated-as -target "${destinoEnsamblado}"
            -c "${carpetaComprobacion}/entrada.s" -o "${carpetaComprobacion}/entrada.o"
        RESULT_VARIABLE resultadoComprobacion
        ERROR_VARIABLE errorComprobacion
        TIMEOUT 5
    )

    if(resultadoComprobacion STREQUAL "0")
        file(GLOB ejemplosValidos CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/examples/validos/*.s")
        if(NOT ejemplosValidos)
            message(FATAL_ERROR "No se encontraron ejemplos para comprobar el ensamblado AArch64.")
        endif()
        foreach(archivoEjemplo IN LISTS ejemplosValidos)
            get_filename_component(nombreEjemplo "${archivoEjemplo}" NAME_WE)
            set(nombrePrueba "TestEnsamblado_${nombreEjemplo}")
            add_test(NAME "${nombrePrueba}" COMMAND ${CMAKE_COMMAND}
                "-DTRADUCTOR=$<TARGET_FILE:x86_64_to_aarch64>"
                "-DENTRADA=${archivoEjemplo}"
                "-DCOMPILADOR=${CMAKE_CXX_COMPILER}"
                "-DDESTINO=${destinoEnsamblado}"
                "-DCARPETA_PRUEBA=${CMAKE_CURRENT_BINARY_DIR}/pruebas_ensamblado/${nombreEjemplo}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/verificar_ensamblado_aarch64.cmake"
            )
            set_tests_properties("${nombrePrueba}" PROPERTIES TIMEOUT 15)
        endforeach()
        message(STATUS "Pruebas de ensamblado AArch64 disponibles para el corpus válido.")
    else()
        message(STATUS "Ensamblado AArch64 no disponible en el compilador configurado: ${errorComprobacion}")
    endif()
else()
    message(STATUS "Las pruebas de ensamblado AArch64 requieren Clang con interfaz de línea de comandos GNU.")
endif()

# Ejecutar el ensamblador traducido en el host soportado, con un tiempo limite.
if(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$" AND NOT CMAKE_CROSSCOMPILING)
    add_test(NAME TestLlamadasNativas COMMAND ${CMAKE_COMMAND}
        "-DTRADUCTOR=$<TARGET_FILE:x86_64_to_aarch64>"
        "-DENTRADA=${CMAKE_CURRENT_SOURCE_DIR}/examples/validos/09_llamadas_anidadas.s"
        "-DCOMPILADOR=${CMAKE_CXX_COMPILER}"
        "-DCARPETA_PRUEBA=${CMAKE_CURRENT_BINARY_DIR}/prueba_llamadas_nativas"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/verificar_llamadas_nativas.cmake"
    )
    set_tests_properties(TestLlamadasNativas PROPERTIES TIMEOUT 20)

    set(carpetaReferencia "${CMAKE_CURRENT_BINARY_DIR}/comprobar_ejecucion_x86")
    file(MAKE_DIRECTORY "${carpetaReferencia}")
    file(WRITE "${carpetaReferencia}/comprobar.cpp" "int main() { return 0; }\n")
    execute_process(
        COMMAND "${CMAKE_CXX_COMPILER}" -std=c++17 -arch x86_64
            "${carpetaReferencia}/comprobar.cpp" -o "${carpetaReferencia}/comprobar"
        RESULT_VARIABLE resultadoCompilacionX86
        ERROR_VARIABLE errorCompilacionX86
        TIMEOUT 10
    )
    if(resultadoCompilacionX86 STREQUAL "0")
        execute_process(
            COMMAND "${carpetaReferencia}/comprobar"
            RESULT_VARIABLE resultadoEjecucionX86
            ERROR_VARIABLE errorEjecucionX86
            TIMEOUT 5
        )
        if(resultadoEjecucionX86 STREQUAL "0")
            file(GLOB ejemplosFuncionales CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/funcionales/*.s")
            if(NOT ejemplosFuncionales)
                message(FATAL_ERROR "No se encontraron funciones para comparar x86-64 y AArch64.")
            endif()
            foreach(archivoFuncion IN LISTS ejemplosFuncionales)
                get_filename_component(nombreFuncion "${archivoFuncion}" NAME_WE)
                set(nombrePrueba "TestFuncional_${nombreFuncion}")
                add_test(NAME "${nombrePrueba}" COMMAND ${CMAKE_COMMAND}
                    "-DTRADUCTOR=$<TARGET_FILE:x86_64_to_aarch64>"
                    "-DENTRADA=${archivoFuncion}"
                    "-DCOMPILADOR=${CMAKE_CXX_COMPILER}"
                    "-DPROGRAMA_PRUEBA=${CMAKE_CURRENT_SOURCE_DIR}/tests/comparar_funciones.cpp"
                    "-DCARPETA_PRUEBA=${CMAKE_CURRENT_BINARY_DIR}/pruebas_funcionales/${nombreFuncion}"
                    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/verificar_funciones.cmake"
                )
                set_tests_properties("${nombrePrueba}" PROPERTIES TIMEOUT 40)
            endforeach()
            message(STATUS "Comparación funcional x86-64/AArch64 disponible en este host.")
        else()
            message(STATUS "Ejecución x86-64 no disponible: ${resultadoEjecucionX86} ${errorEjecucionX86}")
        endif()
    else()
        message(STATUS "Compilación x86-64 no disponible: ${resultadoCompilacionX86} ${errorCompilacionX86}")
    endif()
endif()

option(CONSTRUIR_GUI "Construir la interfaz gráfica con Qt Widgets" OFF)
if(CONSTRUIR_GUI)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

    # La ventana y el panel del asistente, compartidos por la aplicacion y sus pruebas.
    add_library(ventana_grafica STATIC
        src/gui/editor_codigo.cpp
        src/gui/estilo_visual.cpp
        src/gui/opciones_ventana.cpp
        src/gui/panel_asistente.cpp
        src/gui/ventana_traductor.cpp
    )
    target_include_directories(ventana_grafica PUBLIC src/gui)
    target_link_libraries(ventana_grafica PUBLIC asistente Qt6::Widgets Qt6::Network)

    add_executable(x86_64_to_aarch64_gui src/gui/main_gui.cpp)
    target_link_libraries(x86_64_to_aarch64_gui PRIVATE ventana_grafica)
    # Documentacion que consulta el asistente si no se indica otra carpeta al iniciar la ventana.
    target_compile_definitions(x86_64_to_aarch64_gui PRIVATE
        RAIZ_PROYECTO="${CMAKE_CURRENT_SOURCE_DIR}"
    )

    # Registra una suite de la interfaz grafica: se ejecuta sin pantalla.
    function(agregar_prueba_grafica nombreObjetivo nombrePrueba)
        add_executable(${nombreObjetivo} tests/${nombreObjetivo}.cpp)
        target_link_libraries(${nombreObjetivo} PRIVATE ventana_grafica)
        target_compile_definitions(${nombreObjetivo} PRIVATE
            RAIZ_PROYECTO="${CMAKE_CURRENT_SOURCE_DIR}"
        )
        conservar_assert(${nombreObjetivo})
        add_test(NAME ${nombrePrueba} COMMAND ${nombreObjetivo} ${ARGN})
        set_tests_properties(${nombrePrueba} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
        set(objetivosPrueba ${objetivosPrueba} ${nombreObjetivo} PARENT_SCOPE)
    endfunction()

    agregar_prueba_grafica(test_ventana_traductor TestVentanaTraductor
        "${CMAKE_CURRENT_BINARY_DIR}/ventana_traductor.png")
    # El panel del asistente se prueba contra un servicio falso: no necesita ningun modelo.
    agregar_prueba_grafica(test_panel_asistente TestPanelAsistente)
    agregar_prueba_grafica(test_opciones_ventana TestOpcionesVentana)

    # Pasa las preguntas de evaluacion por un modelo servido en el equipo. Usa la red de Qt
    # para consultar al servicio, igual que la ventana.
    add_executable(evaluar_modelo EXCLUDE_FROM_ALL
        tests/asistente/evaluar_modelo.cpp
        tests/asistente/calificacion_respuesta.cpp
        tests/asistente/preguntas_evaluacion.cpp
    )
    target_include_directories(evaluar_modelo PRIVATE tests/asistente)
    target_link_libraries(evaluar_modelo PRIVATE asistente Qt6::Network)
endif()

# Documentos de la base de conocimiento que se derivan del nucleo. El objetivo "conocimiento"
# los regenera en docs/conocimiento; la prueba comprueba que los guardados siguen al dia.
add_executable(generar_conocimiento tests/generar_conocimiento.cpp)
target_link_libraries(generar_conocimiento PRIVATE traductor_nucleo)

add_custom_target(conocimiento
    COMMAND generar_conocimiento "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/docs/conocimiento"
    COMMENT "Regenerando docs/conocimiento desde el nucleo"
)

add_test(NAME TestBaseConocimiento COMMAND ${CMAKE_COMMAND}
    "-DGENERADOR=$<TARGET_FILE:generar_conocimiento>"
    "-DRAIZ_PROYECTO=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DCARPETA_PRUEBA=${CMAKE_CURRENT_BINARY_DIR}/prueba_conocimiento"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/verificar_conocimiento.cmake"
)
set_tests_properties(TestBaseConocimiento PROPERTIES TIMEOUT 15)

# Informe de la busqueda del asistente sobre las preguntas de evaluacion.
add_executable(medir_recuperacion EXCLUDE_FROM_ALL
    tests/asistente/medir_recuperacion.cpp
    tests/asistente/medicion_recuperacion.cpp
    tests/asistente/preguntas_evaluacion.cpp
)
target_include_directories(medir_recuperacion PRIVATE tests/asistente)
target_link_libraries(medir_recuperacion PRIVATE asistente)

add_executable(medir_corpus EXCLUDE_FROM_ALL tests/medir_corpus.cpp)
target_link_libraries(medir_corpus PRIVATE traductor_nucleo)

add_custom_target(metricas
    COMMAND ${CMAKE_COMMAND}
        "-DMEDIDOR=$<TARGET_FILE:medir_corpus>"
        "-DCTEST=${CMAKE_CTEST_COMMAND}"
        "-DRAIZ_PROYECTO=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DCARPETA_BUILD=${CMAKE_CURRENT_BINARY_DIR}"
        "-DCONFIGURACION=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/registrar_metricas.cmake"
    DEPENDS medir_corpus x86_64_to_aarch64 generar_conocimiento ${objetivosPrueba}
    USES_TERMINAL
)

