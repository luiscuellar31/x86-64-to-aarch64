#include "traductor.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// Genera los documentos de la base de conocimiento que se derivan del nucleo: ejecuta el
// traductor sobre programas de ejemplo y escribe lo que realmente produce. Asi una regla,
// una explicacion o un diagnostico no pueden decir una cosa en el codigo y otra en el documento.

static const std::string kAvisoDeGeneracion =
    "> Documento generado desde el núcleo del traductor con el objetivo `conocimiento` de CMake. "
    "No se edita a mano: cada regla, explicación y diagnóstico es lo que el traductor produce.\n";

// ---------------------------------------------------------------------------------------
// Reglas de traduccion
// ---------------------------------------------------------------------------------------

struct EjemploDeRegla {
    std::string grupo;    // Encabezado bajo el que se agrupa
    std::string forma;    // Forma de la instruccion x86-64 que ilustra
    std::string programa; // Programa valido completo
    int lineaDeLaRegla;   // Linea del programa cuya regla se documenta
};

static const std::string kProgramaConMarco =
    "push rbp\nmov rbp, rsp\nsub rsp, 16\nmov rax, [rbp - 8]\nmov [rbp - 16], rbx\nmov rsp, rbp\npop rbp\nret\n";

static const std::vector<EjemploDeRegla> kEjemplosDeReglas = {
    {"Movimiento de datos", "mov reg, reg", "mov rbx, rax\nret\n", 1},
    {"Movimiento de datos", "mov reg, imm", "mov rax, 42\nret\n", 1},
    {"Movimiento de datos", "mov reg, [rbp - imm]", kProgramaConMarco, 4},
    {"Movimiento de datos", "mov [rbp - imm], reg", kProgramaConMarco, 5},
    {"Aritmética", "add reg, reg", "add rax, rbx\nret\n", 1},
    {"Aritmética", "add reg, imm", "add rax, 5\nret\n", 1},
    {"Aritmética", "sub reg, reg", "sub rax, rbx\nret\n", 1},
    {"Aritmética", "sub reg, imm", "sub rax, 5\nret\n", 1},
    {"Lógica", "and reg, reg", "and rax, rbx\nret\n", 1},
    {"Lógica", "and reg, imm", "and rax, 15\nret\n", 1},
    {"Lógica", "or reg, reg", "or rax, rbx\nret\n", 1},
    {"Lógica", "or reg, imm", "or rax, 1\nret\n", 1},
    {"Lógica", "xor reg, reg", "xor rax, rbx\nret\n", 1},
    {"Lógica", "xor reg, imm", "xor rax, 255\nret\n", 1},
    {"Comparación", "cmp reg, reg", "cmp rax, rbx\nret\n", 1},
    {"Comparación", "cmp reg, imm", "cmp rax, 10\nret\n", 1},
    {"Saltos", "jmp etiqueta", "jmp fin\nfin: ret\n", 1},
    {"Saltos", "je etiqueta", "cmp rax, rbx\nje fin\nfin: ret\n", 2},
    {"Saltos", "jne etiqueta", "cmp rax, rbx\njne fin\nfin: ret\n", 2},
    {"Saltos", "jl etiqueta", "cmp rax, rbx\njl fin\nfin: ret\n", 2},
    {"Saltos", "jle etiqueta", "cmp rax, rbx\njle fin\nfin: ret\n", 2},
    {"Saltos", "jg etiqueta", "cmp rax, rbx\njg fin\nfin: ret\n", 2},
    {"Saltos", "jge etiqueta", "cmp rax, rbx\njge fin\nfin: ret\n", 2},
    {"Pila", "push reg", "push rbx\npop rbx\nret\n", 1},
    {"Pila", "pop reg", "push rbx\npop rbx\nret\n", 2},
    {"Llamadas y retorno", "call etiqueta", "call duplicar\nret\nduplicar: ret\n", 1},
    {"Llamadas y retorno", "ret", "ret\n", 1},
    {"Etiquetas", "etiqueta:", "inicio:\nret\n", 1}
};

// Escribe una o varias lineas de codigo dentro de una celda de tabla.
static std::string celdaDeCodigo(const std::string& codigo) {
    std::string celda;
    std::stringstream lineas(codigo);
    std::string linea;
    while (std::getline(lineas, linea)) {
        if (!celda.empty()) {
            celda += "<br>";
        }
        celda += "`" + linea + "`";
    }
    return celda;
}

static std::string describirRegistros(const MapeoTraduccion& mapeo) {
    std::string texto;
    for (const auto& registro : mapeo.registrosUsados) {
        if (!texto.empty()) {
            texto += ", ";
        }
        texto += "`" + registro.registroX86 + "` → `" + registro.registroAArch64 + "`";
    }
    return texto;
}

static std::string generarReglas() {
    std::stringstream documento;
    documento << "# Reglas de Traducción\n\n" << kAvisoDeGeneracion << "\n"
              << "Cada regla tiene un identificador, que el traductor muestra en sus explicaciones, en el "
              << "volcado de la representación intermedia y en la interfaz gráfica. Las formas admitidas y "
              << "sus restricciones están en [INSTRUCCIONES_SOPORTADAS.md](../INSTRUCCIONES_SOPORTADAS.md).\n";

    std::vector<std::string> reglasDocumentadas;
    std::string grupoActual;
    for (const EjemploDeRegla& ejemplo : kEjemplosDeReglas) {
        ResultadoTraduccion resultado = Traductor::traducir(ejemplo.programa);
        const MapeoTraduccion* mapeo = resultado.buscarMapeoPorLineaX86(ejemplo.lineaDeLaRegla);
        if (!resultado.esExitoso() || mapeo == nullptr) {
            throw std::runtime_error("el ejemplo de '" + ejemplo.forma + "' no se tradujo");
        }
        if (std::find(reglasDocumentadas.begin(), reglasDocumentadas.end(), mapeo->reglaId) !=
            reglasDocumentadas.end()) {
            throw std::runtime_error("dos ejemplos documentan la regla " + mapeo->reglaId);
        }
        reglasDocumentadas.push_back(mapeo->reglaId);

        if (ejemplo.grupo != grupoActual) {
            grupoActual = ejemplo.grupo;
            documento << "\n---\n\n## " << grupoActual << "\n";
        }
        documento << "\n### " << mapeo->reglaId << " — `" << ejemplo.forma << "`\n\n"
                  << mapeo->explicacionCorta << "\n\n"
                  << "| x86-64 | AArch64 |\n| :--- | :--- |\n"
                  << "| " << celdaDeCodigo(mapeo->codigoOrigen) << " | " << celdaDeCodigo(mapeo->codigoDestino) << " |\n";
        if (!mapeo->registrosUsados.empty()) {
            documento << "\nRegistros: " << describirRegistros(*mapeo) << ".\n";
        }
        if (mapeo->lineasDestinoAArch64.size() > 1) {
            documento << "\nUna instrucción x86-64 produce " << mapeo->lineasDestinoAArch64.size()
                      << " instrucciones AArch64.\n";
        }
    }
    return documento.str();
}

// ---------------------------------------------------------------------------------------
// Diagnosticos
// ---------------------------------------------------------------------------------------

struct EjemploDeDiagnostico {
    std::string codigo;
    std::string programa; // Programa cuyo primer diagnostico tiene ese codigo
};

static const std::vector<EjemploDeDiagnostico> kEjemplosDeDiagnosticos = {
    {CodigosDiagnostico::kInstruccionDesconocida, "vmovaps ymm0, ymm1\nret\n"},
    {CodigosDiagnostico::kFormaOperandoNoSoportada, "mov 42, rax\nret\n"},
    {CodigosDiagnostico::kRegistroNoSoportado64Bit, "mov eax, 1\nret\n"},
    {CodigosDiagnostico::kExcesoOperandos, "add rax, rbx, rcx\nret\n"},
    {CodigosDiagnostico::kFaltanOperandos, "mov rax\nret\n"},
    {CodigosDiagnostico::kInmediatoInvalido, "mov rax, 99999999999999999999\nret\n"},
    {CodigosDiagnostico::kOperandoNoCodificable, "add rax, 5000\nret\n"},
    {CodigosDiagnostico::kSintaxisInvalida, "add rax 5\nret\n"},
    {CodigosDiagnostico::kEtiquetaNoDefinida, "jmp destino\nret\n"},
    {CodigosDiagnostico::kEtiquetaDuplicada, "inicio: mov rax, 1\ninicio: ret\n"},
    {CodigosDiagnostico::kEtiquetaReservada, "x0:\nret\n"},
    {CodigosDiagnostico::kFlagsSinCmp, "bucle:\nsub rcx, 1\njne bucle\nret\n"},
    {CodigosDiagnostico::kPilaNoEquivalente, "push rax\npush rbx\nmov rcx, [rsp + 8]\npop rbx\npop rax\nret\n"}
};

// Una instruccion por cada familia que el subconjunto excluye a proposito.
static const std::vector<std::string> kInstruccionesExcluidas = {
    "vmovaps ymm0, ymm1", "movaps xmm0, xmm1", "fld [rbp]", "ja fin", "jz fin", "inc rax",
    "imul rax, rbx", "shl rax, 2", "cmovg rax, rbx", "global inicio", "instruccion_inventada rax"
};

static Diagnostico primerDiagnostico(const std::string& programa, const std::string& codigoEsperado) {
    ResultadoTraduccion resultado = Traductor::traducir(programa);
    if (resultado.diagnosticos.empty() || resultado.diagnosticos[0].codigo != codigoEsperado) {
        throw std::runtime_error("el ejemplo de " + codigoEsperado + " no produjo ese diagnostico");
    }
    return resultado.diagnosticos[0];
}

static std::string generarDiagnosticos() {
    std::stringstream documento;
    documento << "# Diagnósticos\n\n" << kAvisoDeGeneracion << "\n"
              << "Un programa rechazado no genera salida AArch64. Cada error indica la línea, un código, "
              << "el motivo, la categoría del problema y una sugerencia.\n";

    for (const EjemploDeDiagnostico& ejemplo : kEjemplosDeDiagnosticos) {
        Diagnostico diagnostico = primerDiagnostico(ejemplo.programa, ejemplo.codigo);
        AyudaDeDiagnostico ayudaGeneral = ayudaDeDiagnostico(ejemplo.codigo);

        documento << "\n---\n\n## " << ejemplo.codigo << " — " << ayudaGeneral.categoria << "\n\n"
                  << "Sugerencia general: " << ayudaGeneral.sugerencia << ".\n\n"
                  << "Programa de ejemplo:\n\n```asm\n" << ejemplo.programa << "```\n\n"
                  << "Diagnóstico:\n\n```text\n" << diagnostico.formatearConAyuda() << "\n```\n";

        if (ejemplo.codigo != CodigosDiagnostico::kInstruccionDesconocida) {
            continue;
        }
        documento << "\n### Familias de instrucciones excluidas\n\n"
                  << "El diagnóstico de una instrucción fuera del subconjunto nombra su familia y, cuando "
                  << "existe, la forma soportada que la reemplaza.\n\n"
                  << "| Instrucción | Categoría | Sugerencia |\n| :--- | :--- | :--- |\n";
        for (const std::string& instruccion : kInstruccionesExcluidas) {
            Diagnostico excluida = primerDiagnostico(instruccion + "\nfin: ret\n", ejemplo.codigo);
            documento << "| `" << instruccion << "` | " << excluida.ayuda.categoria << " | "
                      << excluida.ayuda.sugerencia << " |\n";
        }
    }
    return documento.str();
}

// ---------------------------------------------------------------------------------------
// Ejemplos traducidos
// ---------------------------------------------------------------------------------------

static std::string leerArchivo(const std::filesystem::path& ruta) {
    std::ifstream archivo(ruta);
    if (!archivo.is_open()) {
        throw std::runtime_error("no se pudo leer " + ruta.string());
    }
    std::stringstream contenido;
    contenido << archivo.rdbuf();
    return contenido.str();
}

static std::vector<std::filesystem::path> listarProgramas(const std::filesystem::path& carpeta) {
    std::vector<std::filesystem::path> programas;
    for (const auto& entrada : std::filesystem::directory_iterator(carpeta)) {
        if (entrada.is_regular_file() && entrada.path().extension() == ".s") {
            programas.push_back(entrada.path());
        }
    }
    // El orden del sistema de archivos no es estable; el documento debe salir siempre igual.
    std::sort(programas.begin(), programas.end());
    return programas;
}

static std::string generarEjemplos(const std::filesystem::path& carpetaDeEjemplos) {
    std::stringstream documento;
    documento << "# Ejemplos Traducidos\n\n" << kAvisoDeGeneracion << "\n"
              << "Programas completos de `examples/validos/` con su traducción y la regla aplicada a cada línea.\n";

    for (const std::filesystem::path& ruta : listarProgramas(carpetaDeEjemplos)) {
        std::string codigoX86 = leerArchivo(ruta);
        ResultadoTraduccion resultado = Traductor::traducir(codigoX86);
        if (!resultado.esExitoso()) {
            throw std::runtime_error("el ejemplo " + ruta.filename().string() + " no se tradujo");
        }

        documento << "\n---\n\n## " << ruta.filename().string() << "\n\n"
                  << "Programa x86-64:\n\n```asm\n" << codigoX86 << "```\n\n"
                  << "Traducción AArch64:\n\n```asm\n" << resultado.codigoGenerado << "```\n\n"
                  << "| Línea | x86-64 | AArch64 | Regla |\n| ---: | :--- | :--- | :--- |\n";
        for (const MapeoTraduccion& mapeo : resultado.mapeos) {
            documento << "| " << mapeo.lineaOrigenX86 << " | " << celdaDeCodigo(mapeo.codigoOrigen) << " | "
                      << celdaDeCodigo(mapeo.codigoDestino) << " | " << mapeo.reglaId << " |\n";
        }
    }
    return documento.str();
}

static void escribirArchivo(const std::filesystem::path& ruta, const std::string& contenido) {
    std::ofstream archivo(ruta);
    archivo << contenido;
    archivo.close();
    if (archivo.fail()) {
        throw std::runtime_error("no se pudo escribir " + ruta.string());
    }
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Uso: generar_conocimiento <raiz_del_proyecto> <carpeta_de_salida>\n";
        return 2;
    }
    try {
        std::filesystem::path raizDelProyecto = argv[1];
        std::filesystem::path carpetaDeSalida = argv[2];
        std::filesystem::create_directories(carpetaDeSalida);

        escribirArchivo(carpetaDeSalida / "REGLAS_TRADUCCION.md", generarReglas());
        escribirArchivo(carpetaDeSalida / "DIAGNOSTICOS.md", generarDiagnosticos());
        escribirArchivo(carpetaDeSalida / "EJEMPLOS.md", generarEjemplos(raizDelProyecto / "examples" / "validos"));
    } catch (const std::exception& error) {
        std::cerr << "Error al generar la base de conocimiento: " << error.what() << "\n";
        return 1;
    }
    return 0;
}
