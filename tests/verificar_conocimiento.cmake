# Comprueba que los documentos generados de docs/conocimiento coinciden con lo que produce el nucleo.
file(REMOVE_RECURSE "${CARPETA_PRUEBA}")
file(MAKE_DIRECTORY "${CARPETA_PRUEBA}")

execute_process(
    COMMAND "${GENERADOR}" "${RAIZ_PROYECTO}" "${CARPETA_PRUEBA}"
    RESULT_VARIABLE resultadoGeneracion
    ERROR_VARIABLE errorGeneracion
    TIMEOUT 10
)
if(NOT resultadoGeneracion STREQUAL "0")
    message(FATAL_ERROR "Fallo al generar la base de conocimiento (${resultadoGeneracion}):\n${errorGeneracion}")
endif()

foreach(documento REGLAS_TRADUCCION.md DIAGNOSTICOS.md EJEMPLOS.md)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E compare_files
            "${RAIZ_PROYECTO}/docs/conocimiento/${documento}" "${CARPETA_PRUEBA}/${documento}"
        RESULT_VARIABLE resultadoComparacion
    )
    if(NOT resultadoComparacion STREQUAL "0")
        message(FATAL_ERROR
            "docs/conocimiento/${documento} no coincide con lo que genera el nucleo. "
            "Regenere los documentos con el objetivo 'conocimiento' y revise la diferencia.")
    endif()
endforeach()
