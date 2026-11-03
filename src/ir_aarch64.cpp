#include "ir_aarch64.hpp"
#include <sstream>

std::string codigoOperacionAArch64ATexto(CodigoOperacionAArch64 codigo) {
    switch (codigo) {
        case CodigoOperacionAArch64::Etiqueta:
            return "etiqueta";
        case CodigoOperacionAArch64::Mov:
            return "mov";
        case CodigoOperacionAArch64::Add:
            return "add";
        case CodigoOperacionAArch64::Sub:
            return "sub";
        case CodigoOperacionAArch64::And:
            return "and";
        case CodigoOperacionAArch64::Orr:
            return "orr";
        case CodigoOperacionAArch64::Eor:
            return "eor";
        case CodigoOperacionAArch64::Cmp:
            return "cmp";
        case CodigoOperacionAArch64::B:
            return "b";
        case CodigoOperacionAArch64::BEq:
            return "b.eq";
        case CodigoOperacionAArch64::BNe:
            return "b.ne";
        case CodigoOperacionAArch64::BLt:
            return "b.lt";
        case CodigoOperacionAArch64::BLe:
            return "b.le";
        case CodigoOperacionAArch64::BGt:
            return "b.gt";
        case CodigoOperacionAArch64::BGe:
            return "b.ge";
        case CodigoOperacionAArch64::Ldr:
            return "ldr";
        case CodigoOperacionAArch64::Str:
            return "str";
        case CodigoOperacionAArch64::Bl:
            return "bl";
        case CodigoOperacionAArch64::Ret:
            return "ret";
        case CodigoOperacionAArch64::Desconocido:
        default:
            return "desconocido";
    }
}

OperandoMemoriaAArch64::OperandoMemoriaAArch64()
    : registroBase(""), desplazamiento(0), modo(ModoIndexadoAArch64::Offset) {
}

OperandoMemoriaAArch64::OperandoMemoriaAArch64(const std::string& base, int64_t desp, ModoIndexadoAArch64 modoIndex)
    : registroBase(base), desplazamiento(desp), modo(modoIndex) {
}

std::string OperandoMemoriaAArch64::emitirTexto() const {
    if (modo == ModoIndexadoAArch64::PreIndexado) {
        return "[" + registroBase + ", #" + std::to_string(desplazamiento) + "]!";
    }
    if (modo == ModoIndexadoAArch64::PostIndexado) {
        return "[" + registroBase + "], #" + std::to_string(desplazamiento);
    }
    // Offset regular
    if (desplazamiento == 0) {
        return "[" + registroBase + "]";
    }
    return "[" + registroBase + ", #" + std::to_string(desplazamiento) + "]";
}

OperandoAArch64::OperandoAArch64()
    : tipo(TipoOperandoAArch64::Desconocido), valor(""), valorNumerico(0), memoria() {
}

OperandoAArch64::OperandoAArch64(TipoOperandoAArch64 tipoOp, const std::string& valorTexto, int64_t valorNum)
    : tipo(tipoOp), valor(valorTexto), valorNumerico(valorNum), memoria() {
}

OperandoAArch64::OperandoAArch64(const OperandoMemoriaAArch64& opMemoria)
    : tipo(TipoOperandoAArch64::Memoria), valor(opMemoria.emitirTexto()), valorNumerico(0), memoria(opMemoria) {
}

bool OperandoAArch64::esRegistro() const {
    return tipo == TipoOperandoAArch64::Registro;
}

bool OperandoAArch64::esInmediato() const {
    return tipo == TipoOperandoAArch64::Inmediato;
}

bool OperandoAArch64::esEtiqueta() const {
    return tipo == TipoOperandoAArch64::Etiqueta;
}

bool OperandoAArch64::esMemoria() const {
    return tipo == TipoOperandoAArch64::Memoria;
}

OperandoAArch64 OperandoAArch64::crearRegistro(const std::string& nombreRegistro) {
    return OperandoAArch64(TipoOperandoAArch64::Registro, nombreRegistro, 0);
}

OperandoAArch64 OperandoAArch64::crearInmediato(int64_t valorNum) {
    return OperandoAArch64(TipoOperandoAArch64::Inmediato, std::to_string(valorNum), valorNum);
}

OperandoAArch64 OperandoAArch64::crearInmediatoHexadecimal(int64_t valorNum) {
    // La magnitud se calcula sin signo para que el minimo de int64_t no desborde al negarlo.
    uint64_t magnitud = static_cast<uint64_t>(valorNum);
    std::string signo = "";
    if (valorNum < 0) {
        magnitud = 0 - magnitud;
        signo = "-";
    }

    std::stringstream textoHexadecimal;
    textoHexadecimal << signo << "0x" << std::hex << magnitud;
    return OperandoAArch64(TipoOperandoAArch64::Inmediato, textoHexadecimal.str(), valorNum);
}

OperandoAArch64 OperandoAArch64::crearEtiqueta(const std::string& nombreEtiqueta) {
    return OperandoAArch64(TipoOperandoAArch64::Etiqueta, nombreEtiqueta, 0);
}

OperandoAArch64 OperandoAArch64::crearMemoria(const std::string& registroBase, int64_t desplazamiento, ModoIndexadoAArch64 modo) {
    OperandoMemoriaAArch64 operandoMemoria(registroBase, desplazamiento, modo);
    return OperandoAArch64(operandoMemoria);
}

OperandoAArch64 OperandoAArch64::crearMemoria(const OperandoMemoriaAArch64& opMemoria) {
    return OperandoAArch64(opMemoria);
}

std::string OperandoAArch64::emitirTexto() const {
    if (tipo == TipoOperandoAArch64::Memoria) {
        return memoria.emitirTexto();
    }
    if (tipo == TipoOperandoAArch64::Inmediato) {
        return "#" + valor;
    }
    return valor;
}

InstruccionAArch64::InstruccionAArch64(CodigoOperacionAArch64 codigo, int linea)
    : codigoOperacion(codigo), etiqueta(""), lineaOrigen(linea), reglaId(""), explicacion("") {
}

bool InstruccionAArch64::esEtiquetaPura() const {
    return codigoOperacion == CodigoOperacionAArch64::Etiqueta;
}

void InstruccionAArch64::agregarOperando(const OperandoAArch64& operando) {
    operandos.push_back(operando);
}

std::string InstruccionAArch64::emitirTexto() const {
    if (esEtiquetaPura()) {
        return etiqueta + ":";
    }

    std::string cuerpo = codigoOperacionAArch64ATexto(codigoOperacion);

    if (!operandos.empty()) {
        cuerpo += " ";
        for (size_t indice = 0; indice < operandos.size(); ++indice) {
            if (indice > 0) {
                cuerpo += ", ";
            }
            cuerpo += operandos[indice].emitirTexto();
        }
    }

    if (!etiqueta.empty()) {
        return etiqueta + ": " + cuerpo;
    }

    return cuerpo;
}
