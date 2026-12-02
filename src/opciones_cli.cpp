#include "opciones_cli.hpp"
#include "traductor.hpp"
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>

ResultadoParseoCLI AnalizadorCLI::parsear(int argc, char* argv[]) {
    ResultadoParseoCLI resultado;

    // Sin argumentos se ejecuta la demostracion interna
    if (argc <= 1) {
        resultado.opciones.ejecutarDemo = true;
        return resultado;
    }

    for (int indiceArgumento = 1; indiceArgumento < argc; ++indiceArgumento) {
        std::string argumento = argv[indiceArgumento];

        if (argumento == "-h" || argumento == "--help") {
            resultado.opciones.mostrarAyuda = true;
        } else if (argumento == "-v" || argumento == "--version") {
            resultado.opciones.mostrarVersion = true;
        } else if (argumento == "--explain") {
            resultado.opciones.explicar = true;
        } else if (argumento == "--dump-ir") {
            resultado.opciones.volcarIR = true;
        } else if (argumento == "-o" || argumento == "--output") {
            if (indiceArgumento + 1 < argc) {
                indiceArgumento++;
                resultado.opciones.archivoSalida = argv[indiceArgumento];
            } else {
                resultado.exito = false;
                resultado.mensajeError = "Error: la opción '" + argumento + "' requiere un argumento con la ruta del archivo.";
                return resultado;
            }
        } else if (argumento.rfind("-o", 0) == 0 && argumento.size() > 2) {
            // Soporte para forma pegada: -oarchivo.s
            resultado.opciones.archivoSalida = argumento.substr(2);
        } else if (!argumento.empty() && argumento[0] == '-') {
            resultado.exito = false;
            resultado.mensajeError = "Error: opción desconocida '" + argumento + "'. Use --help para consultar las opciones disponibles.";
            return resultado;
        } else {
            // Argumento posicional (archivo de entrada)
            if (resultado.opciones.archivoEntrada.empty()) {
                resultado.opciones.archivoEntrada = argumento;
            } else {
                resultado.exito = false;
                resultado.mensajeError = "Error: se especificó más de un archivo de entrada ('" +
                                   resultado.opciones.archivoEntrada + "' y '" + argumento + "').";
                return resultado;
            }
        }
    }

    // Validacion: si no se pide ayuda ni version, debe existir un archivo de entrada
    if (!resultado.opciones.mostrarAyuda && !resultado.opciones.mostrarVersion && resultado.opciones.archivoEntrada.empty()) {
        resultado.exito = false;
        resultado.mensajeError = "Error: no se especificó ningún archivo de entrada. Use --help para consultar el uso.";
        return resultado;
    }

    return resultado;
}

void AnalizadorCLI::mostrarAyuda(std::ostream& salida) {
    salida << "Uso: x86_64_to_aarch64 [opciones] [archivo_entrada]\n\n"
           << "Traductor estatico determinista de ensamblador x86-64 a AArch64.\n\n"
           << "Opciones:\n"
           << "  -h, --help               Muestra este mensaje de ayuda y termina.\n"
           << "  -v, --version            Muestra la version del traductor y termina.\n"
           << "  -o, --output <archivo>   Escribe el codigo AArch64 generado en el archivo indicado.\n"
           << "  --explain                Muestra explicaciones didacticas de las reglas aplicadas.\n"
           << "  --dump-ir                Vuelca la representacion intermedia (IR x86-64 y AArch64).\n\n"
           << "Comportamiento por defecto:\n"
           << "  Sin opciones ni archivo: Traduce un programa de ejemplo incluido.\n"
           << "  Con archivo de entrada:  Emite el codigo ensamblador AArch64 a la salida estandar\n"
           << "                           (o al archivo especificado mediante -o).\n";
}

void AnalizadorCLI::mostrarVersion(std::ostream& salida) {
    salida << "x86_64_to_aarch64 version " << VERSION_TRADUCTOR << "\n"
           << "Traductor estatico de ensamblador x86-64 a AArch64 (subconjunto entero de 64 bits)\n";
}

static void ejecutarDemostracion(std::ostream& salida) {
    salida << "=== Demostracion del Traductor x86-64 a AArch64 ===\n\n";

    std::string programaEjemplo =
        "; Programa x86-64 de prueba\n"
        "inicio:\n"
        "    mov rax, 42       ; valor inicial\n"
        "    mov rbx, 10\n"
        "    add rax, rbx      ; suma de registros\n"
        "    sub rax, 2        ; resta inmediata\n"
        "    ret               ; retornar resultado\n";

    salida << "[Programa x86-64 de Entrada]:\n" << programaEjemplo << "\n";

    ResultadoTraduccion resultado = Traductor::traducir(programaEjemplo);
    salida << resultado.resumenFormateado();
    salida << "\nUso como CLI: ./x86_64_to_aarch64 [opciones] <archivo.s>\n";
}

// Devuelve el contenido del archivo, o un valor vacio tras informar por que no pudo leerse.
static std::optional<std::string> leerArchivoEntrada(const std::string& ruta, std::ostream& error) {
    std::ifstream archivoEntrada(ruta);
    if (!archivoEntrada.is_open()) {
        error << "Error: no se pudo abrir el archivo de entrada \"" << ruta << "\".\n";
        return std::nullopt;
    }

    std::stringstream flujoEntrada;
    flujoEntrada << archivoEntrada.rdbuf();
    if (archivoEntrada.bad()) {
        error << "Error: fallo la lectura del archivo de entrada \"" << ruta << "\".\n";
        return std::nullopt;
    }
    return flujoEntrada.str();
}

// Devuelve false, tras informar el motivo, si el archivo no pudo crearse o escribirse completo.
static bool escribirArchivoSalida(const std::string& ruta, const std::string& codigoGenerado, std::ostream& error) {
    std::ofstream archivoSalida(ruta);
    if (!archivoSalida.is_open()) {
        error << "Error: no se pudo crear o escribir en el archivo de salida \"" << ruta << "\".\n";
        return false;
    }

    archivoSalida << codigoGenerado;
    archivoSalida.close();
    if (archivoSalida.fail()) {
        error << "Error: no se pudo completar la escritura del archivo de salida \"" << ruta << "\".\n";
        return false;
    }
    return true;
}

int AnalizadorCLI::ejecutar(const OpcionesCLI& opciones, std::ostream& salida, std::ostream& error) {
    if (opciones.mostrarAyuda) {
        mostrarAyuda(salida);
        return 0;
    }

    if (opciones.mostrarVersion) {
        mostrarVersion(salida);
        return 0;
    }

    if (opciones.ejecutarDemo) {
        ejecutarDemostracion(salida);
        return 0;
    }

    // Un directorio se abre sin error pero no entrega contenido: se traduciria como un programa vacio.
    std::error_code errorDeConsulta;
    if (std::filesystem::is_directory(opciones.archivoEntrada, errorDeConsulta)) {
        error << "Error: la entrada \"" << opciones.archivoEntrada << "\" es un directorio, no un archivo.\n";
        return 1;
    }

    // Escribir la salida sobre la propia entrada destruiria el programa de origen.
    if (!opciones.archivoSalida.empty() &&
        std::filesystem::equivalent(opciones.archivoEntrada, opciones.archivoSalida, errorDeConsulta)) {
        error << "Error: el archivo de salida \"" << opciones.archivoSalida << "\" es el mismo archivo de entrada.\n";
        return 1;
    }

    std::optional<std::string> codigoFuente = leerArchivoEntrada(opciones.archivoEntrada, error);
    if (!codigoFuente.has_value()) {
        return 1;
    }

    ResultadoTraduccion resultado = Traductor::traducir(*codigoFuente);
    if (!resultado.esExitoso()) {
        error << "Error en la traduccion de \"" << opciones.archivoEntrada << "\":\n";
        for (const auto& diagnostico : resultado.diagnosticos) {
            error << "  " << diagnostico.formatearConAyuda() << "\n";
        }
        return 1;
    }

    if (opciones.volcarIR) {
        salida << resultado.volcadoIR() << "\n";
    }

    if (opciones.explicar) {
        salida << resultado.explicacionesFormateadas() << "\n";
    }

    if (!opciones.archivoSalida.empty()) {
        if (!escribirArchivoSalida(opciones.archivoSalida, resultado.codigoGenerado, error)) {
            return 1;
        }
        salida << "Traduccion completada con exito. Archivo de salida generado: " << opciones.archivoSalida << "\n";
        return 0;
    }

    // Sin archivo de salida el codigo va a la consola; el rotulo lo separa de los informes anteriores.
    if (opciones.volcarIR || opciones.explicar) {
        salida << "[Codigo AArch64 Generado]:\n";
    }
    salida << resultado.codigoGenerado;
    return 0;
}
