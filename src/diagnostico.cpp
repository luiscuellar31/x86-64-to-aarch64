#include "diagnostico.hpp"

std::string severidadDiagnosticoATexto(SeveridadDiagnostico severidad) {
    switch (severidad) {
        case SeveridadDiagnostico::Error:
            return "ERROR";
        case SeveridadDiagnostico::Advertencia:
            return "ADVERTENCIA";
        case SeveridadDiagnostico::Informacion:
            return "INFO";
        default:
            return "DESCONOCIDO";
    }
}

struct AyudaPorCodigo {
    std::string codigo;
    AyudaDeDiagnostico ayuda;
};

AyudaDeDiagnostico ayudaDeDiagnostico(const std::string& codigo) {
    // La tabla se crea en la primera consulta, cuando los codigos ya estan inicializados.
    static const std::vector<AyudaPorCodigo> ayudas = {
        {CodigosDiagnostico::kInstruccionDesconocida,
         {"Instruccion fuera del subconjunto",
          "use mov, add, sub, and, or, xor, cmp, jmp, je, jne, jl, jle, jg, jge, push, pop, call o ret"}},
        {CodigosDiagnostico::kFormaOperandoNoSoportada,
         {"Forma de operandos no soportada",
          "consulte las formas admitidas de la instruccion en docs/INSTRUCCIONES_SOPORTADAS.md"}},
        {CodigosDiagnostico::kRegistroNoSoportado64Bit,
         {"Registro no soportado",
          "use un registro de 64 bits: rax, rbx, rcx, rdx, rsi, rdi, rbp, rsp o de r8 a r15"}},
        {CodigosDiagnostico::kExcesoOperandos,
         {"Cantidad de operandos", "quite los operandos que sobran"}},
        {CodigosDiagnostico::kFaltanOperandos,
         {"Cantidad de operandos", "agregue los operandos que indica el mensaje"}},
        {CodigosDiagnostico::kInmediatoInvalido,
         {"Inmediato invalido",
          "escriba el numero en decimal o con prefijo 0x, dentro del rango que admite la instruccion"}},
        {CodigosDiagnostico::kOperandoNoCodificable,
         {"Operando no codificable en AArch64",
          "use un valor dentro del rango indicado; un inmediato mayor puede cargarse antes en un "
          "registro con mov y usarse desde el registro"}},
        {CodigosDiagnostico::kSintaxisInvalida,
         {"Sintaxis",
          "use sintaxis Intel: el mnemonico, un espacio y los operandos separados por comas"}},
        {CodigosDiagnostico::kEtiquetaNoDefinida,
         {"Etiqueta no definida",
          "defina la etiqueta en el programa o corrija su nombre; se distinguen mayusculas de minusculas"}},
        {CodigosDiagnostico::kEtiquetaDuplicada,
         {"Etiqueta duplicada", "use un nombre distinto para cada etiqueta"}},
        {CodigosDiagnostico::kEtiquetaReservada,
         {"Nombre de etiqueta reservado",
          "elija un nombre que el ensamblador AArch64 no lea como registro, por ejemplo con un prefijo"}},
        {CodigosDiagnostico::kFlagsSinCmp,
         {"Flags", "compare con cmp justo antes del salto condicional"}},
        {CodigosDiagnostico::kPilaNoEquivalente,
         {"Uso de la pila",
          "reserve con 'sub rsp, N' lo que vaya a usar, con N multiplo de 16, y retire cada push "
          "con su pop; las reglas estan en docs/ALCANCE_ABI.md"}}
    };

    for (const AyudaPorCodigo& entrada : ayudas) {
        if (entrada.codigo == codigo) {
            return entrada.ayuda;
        }
    }
    return AyudaDeDiagnostico();
}

Diagnostico::Diagnostico(SeveridadDiagnostico nivel, const std::string& codigoError,
                         int linea, const std::string& textoMensaje, int columna)
    : severidad(nivel), codigo(codigoError),
      numeroLinea(linea), numeroColumna(columna), mensaje(textoMensaje),
      ayuda(ayudaDeDiagnostico(codigoError)) {
}

Diagnostico Diagnostico::crearError(const std::string& codigoError, int linea,
                                    const std::string& mensaje, int columna) {
    return Diagnostico(SeveridadDiagnostico::Error, codigoError, linea, mensaje, columna);
}

Diagnostico Diagnostico::crearAdvertencia(const std::string& codigoError, int linea,
                                          const std::string& mensaje, int columna) {
    return Diagnostico(SeveridadDiagnostico::Advertencia, codigoError, linea, mensaje, columna);
}

std::string Diagnostico::formatear() const {
    std::string encabezado = "linea " + std::to_string(numeroLinea);
    if (numeroColumna > 0) {
        encabezado += ":" + std::to_string(numeroColumna);
    }

    std::string resultado = encabezado + ": [" + codigo + "] " +
                            severidadDiagnosticoATexto(severidad) + ": " + mensaje;
    return resultado;
}

std::string Diagnostico::formatearConAyuda() const {
    std::string texto = formatear();
    if (!ayuda.categoria.empty()) {
        texto += "\n    categoria: " + ayuda.categoria;
    }
    if (!ayuda.sugerencia.empty()) {
        texto += "\n    sugerencia: " + ayuda.sugerencia;
    }
    return texto;
}

void GestorDiagnosticos::agregar(const Diagnostico& diagnostico) {
    listaDiagnosticos.push_back(diagnostico);
}

void GestorDiagnosticos::agregarError(const std::string& codigo, int linea,
                                      const std::string& mensaje, int columna) {
    listaDiagnosticos.push_back(Diagnostico::crearError(codigo, linea, mensaje, columna));
}

void GestorDiagnosticos::agregarAdvertencia(const std::string& codigo, int linea,
                                            const std::string& mensaje, int columna) {
    listaDiagnosticos.push_back(Diagnostico::crearAdvertencia(codigo, linea, mensaje, columna));
}

bool GestorDiagnosticos::tieneErrores() const {
    for (const auto& diagnostico : listaDiagnosticos) {
        if (diagnostico.severidad == SeveridadDiagnostico::Error) {
            return true;
        }
    }
    return false;
}

bool GestorDiagnosticos::estaVacio() const {
    return listaDiagnosticos.empty();
}

size_t GestorDiagnosticos::cantidadTotal() const {
    return listaDiagnosticos.size();
}

size_t GestorDiagnosticos::cantidadErrores() const {
    size_t contador = 0;
    for (const auto& diagnostico : listaDiagnosticos) {
        if (diagnostico.severidad == SeveridadDiagnostico::Error) {
            contador++;
        }
    }
    return contador;
}

size_t GestorDiagnosticos::cantidadAdvertencias() const {
    size_t contador = 0;
    for (const auto& diagnostico : listaDiagnosticos) {
        if (diagnostico.severidad == SeveridadDiagnostico::Advertencia) {
            contador++;
        }
    }
    return contador;
}

const std::vector<Diagnostico>& GestorDiagnosticos::obtenerTodos() const {
    return listaDiagnosticos;
}

void GestorDiagnosticos::limpiar() {
    listaDiagnosticos.clear();
}
