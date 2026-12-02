#include "instruccion.hpp"
#include <stdexcept>

struct NombreOperacion {
    CodigoOperacion codigo;
    std::string mnemonico;
};

// Unica lista de mnemonicos x86-64 reconocidos: sirve para leerlos del texto y para escribirlos.
static const std::vector<NombreOperacion> kNombresOperacion = {
    {CodigoOperacion::Mov, "mov"},
    {CodigoOperacion::Add, "add"},
    {CodigoOperacion::Sub, "sub"},
    {CodigoOperacion::And, "and"},
    {CodigoOperacion::Or, "or"},
    {CodigoOperacion::Xor, "xor"},
    {CodigoOperacion::Cmp, "cmp"},
    {CodigoOperacion::Jmp, "jmp"},
    {CodigoOperacion::Je, "je"},
    {CodigoOperacion::Jne, "jne"},
    {CodigoOperacion::Jl, "jl"},
    {CodigoOperacion::Jle, "jle"},
    {CodigoOperacion::Jg, "jg"},
    {CodigoOperacion::Jge, "jge"},
    {CodigoOperacion::Push, "push"},
    {CodigoOperacion::Pop, "pop"},
    {CodigoOperacion::Call, "call"},
    {CodigoOperacion::Ret, "ret"}
};

std::string codigoOperacionATexto(CodigoOperacion codigo) {
    // Una etiqueta no es un mnemonico: no figura en la tabla para que "etiqueta" no se lea como instruccion.
    if (codigo == CodigoOperacion::Etiqueta) {
        return "etiqueta";
    }
    for (const NombreOperacion& nombre : kNombresOperacion) {
        if (nombre.codigo == codigo) {
            return nombre.mnemonico;
        }
    }
    return "desconocido";
}

CodigoOperacion textoACodigoOperacion(const std::string& texto) {
    for (const NombreOperacion& nombre : kNombresOperacion) {
        if (nombre.mnemonico == texto) {
            return nombre.codigo;
        }
    }
    return CodigoOperacion::Desconocido;
}

std::string tipoOperandoATexto(TipoOperando tipo) {
    switch (tipo) {
        case TipoOperando::Registro:
            return "Registro";
        case TipoOperando::Inmediato:
            return "Inmediato";
        case TipoOperando::Etiqueta:
            return "Etiqueta";
        case TipoOperando::Memoria:
            return "Memoria";
        case TipoOperando::Desconocido:
        default:
            return "Desconocido";
    }
}

OperandoMemoria::OperandoMemoria()
    : registroBase(""), desplazamiento(0), anchoBits(64) {
}

OperandoMemoria::OperandoMemoria(const std::string& base, int64_t desplazamientoEnBytes, int anchoEnBits)
    : registroBase(base), desplazamiento(desplazamientoEnBytes), anchoBits(anchoEnBits) {
}

std::string OperandoMemoria::aTexto() const {
    if (desplazamiento == 0) {
        return "[" + registroBase + "]";
    }
    if (desplazamiento > 0) {
        return "[" + registroBase + " + " + std::to_string(desplazamiento) + "]";
    }
    std::string desplazamientoTexto = std::to_string(desplazamiento);
    std::string magnitudTexto = desplazamientoTexto.substr(1);
    return "[" + registroBase + " - " + magnitudTexto + "]";
}

Operando::Operando(TipoOperando tipoOperando, const std::string& valorTexto, int64_t numero)
    : tipo(tipoOperando), valor(valorTexto), valorNumerico(numero), memoria() {
}

Operando::Operando(const OperandoMemoria& operandoMemoria)
    : tipo(TipoOperando::Memoria), valor(operandoMemoria.aTexto()), valorNumerico(0), memoria(operandoMemoria) {
}

bool Operando::esRegistro() const {
    return tipo == TipoOperando::Registro;
}

bool Operando::esInmediato() const {
    return tipo == TipoOperando::Inmediato;
}

bool Operando::esEtiqueta() const {
    return tipo == TipoOperando::Etiqueta;
}

bool Operando::esMemoria() const {
    return tipo == TipoOperando::Memoria;
}

Operando Operando::crearRegistro(const std::string& nombreRegistro) {
    return Operando(TipoOperando::Registro, nombreRegistro, 0);
}

Operando Operando::crearInmediato(const std::string& valorInmediato) {
    size_t inicioDigitos = 0;
    if (!valorInmediato.empty() && (valorInmediato[0] == '+' || valorInmediato[0] == '-')) {
        inicioDigitos = 1;
    }

    int base = 10;
    std::string digitosPermitidos = "0123456789";
    if (valorInmediato.size() >= inicioDigitos + 2 &&
        valorInmediato[inicioDigitos] == '0' &&
        (valorInmediato[inicioDigitos + 1] == 'x' || valorInmediato[inicioDigitos + 1] == 'X')) {
        base = 16;
        inicioDigitos += 2;
        digitosPermitidos = "0123456789abcdefABCDEF";
    }

    if (inicioDigitos >= valorInmediato.size() ||
        valorInmediato.find_first_not_of(digitosPermitidos, inicioDigitos) != std::string::npos) {
        return Operando(TipoOperando::Desconocido, valorInmediato);
    }

    // Los digitos ya estan validados: la conversion solo puede fallar si el valor no cabe en int64_t.
    // La base explicita impide que un cero inicial se lea como octal.
    try {
        int64_t numero = std::stoll(valorInmediato, nullptr, base);
        return Operando(TipoOperando::Inmediato, valorInmediato, numero);
    } catch (const std::out_of_range&) {
        return Operando(TipoOperando::Desconocido, valorInmediato);
    }
}

Operando Operando::crearEtiqueta(const std::string& nombreEtiqueta) {
    return Operando(TipoOperando::Etiqueta, nombreEtiqueta, 0);
}

Operando Operando::crearMemoria(const std::string& registroBase, int64_t desplazamiento, int anchoBits) {
    OperandoMemoria operandoMemoria(registroBase, desplazamiento, anchoBits);
    return Operando(operandoMemoria);
}

std::string Operando::aTexto() const {
    if (tipo == TipoOperando::Memoria) {
        return "Memoria(" + memoria.aTexto() + ")";
    }
    return tipoOperandoATexto(tipo) + "(\"" + valor + "\")";
}

Instruccion::Instruccion(CodigoOperacion codigo, int linea)
    : codigoOperacion(codigo), numeroLinea(linea), etiqueta("") {
}

Instruccion::Instruccion(CodigoOperacion codigo, const std::vector<Operando>& listaOperandos, int linea)
    : codigoOperacion(codigo), operandos(listaOperandos), numeroLinea(linea), etiqueta("") {
}

bool Instruccion::tieneEtiqueta() const {
    return !etiqueta.empty();
}

bool Instruccion::esEtiquetaPura() const {
    return codigoOperacion == CodigoOperacion::Etiqueta;
}

bool Instruccion::esInstruccion(CodigoOperacion codigo) const {
    return codigoOperacion == codigo;
}

bool Instruccion::esSalto() const {
    return codigoOperacion == CodigoOperacion::Jmp || esSaltoCondicional();
}

bool Instruccion::esSaltoCondicional() const {
    return codigoOperacion == CodigoOperacion::Je ||
           codigoOperacion == CodigoOperacion::Jne ||
           codigoOperacion == CodigoOperacion::Jl ||
           codigoOperacion == CodigoOperacion::Jle ||
           codigoOperacion == CodigoOperacion::Jg ||
           codigoOperacion == CodigoOperacion::Jge;
}

bool Instruccion::esStack() const {
    return codigoOperacion == CodigoOperacion::Push ||
           codigoOperacion == CodigoOperacion::Pop;
}

bool Instruccion::esLlamada() const {
    return codigoOperacion == CodigoOperacion::Call;
}

size_t Instruccion::cantidadOperandos() const {
    return operandos.size();
}

const Operando& Instruccion::operando(size_t indice) const {
    return operandos.at(indice);
}

void Instruccion::agregarOperando(const Operando& operando) {
    operandos.push_back(operando);
}
