#include "opciones_ventana.hpp"

// Convierte el texto de un puerto. Devuelve 0, que no es un puerto valido, si el texto no es un
// numero entre 1 y 65535.
static int leerPuerto(const std::string& texto) {
    if (texto.empty() || texto.size() > 5) {
        return 0;
    }
    int puerto = 0;
    for (char caracter : texto) {
        if (caracter < '0' || caracter > '9') {
            return 0;
        }
        puerto = puerto * 10 + (caracter - '0');
    }
    if (puerto > 65535) {
        return 0;
    }
    return puerto;
}

ResultadoDeOpcionesDeLaVentana analizarOpcionesDeLaVentana(const std::vector<std::string>& argumentos) {
    ResultadoDeOpcionesDeLaVentana resultado;

    for (size_t indice = 0; indice < argumentos.size(); ++indice) {
        const std::string& argumento = argumentos[indice];

        if (argumento == "-h" || argumento == "--help") {
            resultado.opciones.mostrarAyuda = true;
            continue;
        }
        if (argumento != "--port" && argumento != "--docs") {
            resultado.exito = false;
            resultado.mensajeError = "Error: opción desconocida '" + argumento +
                                     "'. Use --help para consultar las opciones disponibles.";
            return resultado;
        }

        // Las dos opciones restantes llevan su valor en el argumento siguiente.
        if (indice + 1 >= argumentos.size()) {
            resultado.exito = false;
            resultado.mensajeError = "Error: la opción '" + argumento + "' requiere un valor.";
            return resultado;
        }
        indice++;
        const std::string& valor = argumentos[indice];

        if (argumento == "--docs") {
            resultado.opciones.carpetaDeLaDocumentacion = valor;
            continue;
        }
        int puerto = leerPuerto(valor);
        if (puerto == 0) {
            resultado.exito = false;
            resultado.mensajeError = "Error: el puerto '" + valor + "' no es un número entre 1 y 65535.";
            return resultado;
        }
        resultado.opciones.puertoDelAsistente = puerto;
    }
    return resultado;
}

void mostrarAyudaDeLaVentana(std::ostream& salida) {
    salida << "Uso: x86_64_to_aarch64_gui [opciones]\n\n"
           << "Ventana del traductor de ensamblador x86-64 a AArch64, con un asistente didáctico local.\n\n"
           << "Opciones:\n"
           << "  -h, --help          Muestra este mensaje de ayuda y termina.\n"
           << "  --port <número>     Puerto de 127.0.0.1 donde escucha el servicio del modelo\n"
           << "                      (por defecto, " << kPuertoPorDefectoDelServicio << ").\n"
           << "  --docs <carpeta>    Carpeta del proyecto cuya documentación consulta el asistente.\n\n"
           << "Documentación del asistente:\n"
           << "  Sin --docs se usa la carpeta del ejecutable, si contiene docs/conocimiento/INDICE.md,\n"
           << "  y si no la carpeta de fuentes con la que se construyó la ventana.\n";
}

std::filesystem::path elegirCarpetaDeLaDocumentacion(const std::string& carpetaIndicada,
                                                     const std::filesystem::path& carpetaDelEjecutable,
                                                     const std::filesystem::path& carpetaDeLasFuentes) {
    if (!carpetaIndicada.empty()) {
        return carpetaIndicada;
    }
    // Permite llevar la ventana a otro equipo copiando la documentacion junto al ejecutable.
    std::error_code errorDeConsulta;
    if (std::filesystem::exists(carpetaDelEjecutable / "docs" / "conocimiento" / "INDICE.md", errorDeConsulta)) {
        return carpetaDelEjecutable;
    }
    return carpetaDeLasFuentes;
}
