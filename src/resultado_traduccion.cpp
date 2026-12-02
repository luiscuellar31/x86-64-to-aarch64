#include "resultado_traduccion.hpp"
#include <sstream>

MapeoTraduccion::MapeoTraduccion()
    : lineaOrigenX86(1), reglaId(""), explicacionCorta(""), codigoOrigen(""), codigoDestino("") {
}

MapeoTraduccion::MapeoTraduccion(int lineaX86, const std::string& regla, const std::string& explicacion)
    : lineaOrigenX86(lineaX86), reglaId(regla), explicacionCorta(explicacion),
      codigoOrigen(""), codigoDestino("") {
}

bool ResultadoTraduccion::esExitoso() const {
    return !tieneErrores();
}

bool ResultadoTraduccion::tieneErrores() const {
    for (const auto& diagnostico : diagnosticos) {
        if (diagnostico.severidad == SeveridadDiagnostico::Error) {
            return true;
        }
    }
    return false;
}

void ResultadoTraduccion::agregarDiagnostico(const Diagnostico& diagnostico) {
    diagnosticos.push_back(diagnostico);
}

void ResultadoTraduccion::agregarMapeo(const MapeoTraduccion& mapeo) {
    mapeos.push_back(mapeo);
}

const MapeoTraduccion* ResultadoTraduccion::buscarMapeoPorLineaX86(int lineaX86) const {
    for (const auto& mapeo : mapeos) {
        if (mapeo.lineaOrigenX86 == lineaX86) {
            return &mapeo;
        }
    }
    return nullptr;
}

const MapeoTraduccion* ResultadoTraduccion::buscarMapeoPorLineaAArch64(int lineaAArch64) const {
    for (const auto& mapeo : mapeos) {
        for (int lineaDestino : mapeo.lineasDestinoAArch64) {
            if (lineaDestino == lineaAArch64) {
                return &mapeo;
            }
        }
    }
    return nullptr;
}

std::string ResultadoTraduccion::resumenFormateado() const {
    std::stringstream flujoSalida;
    flujoSalida << "=== Resultado de Traduccion ===\n";
    flujoSalida << "Estado: ";
    if (esExitoso()) {
        flujoSalida << "EXITOSO";
    } else {
        flujoSalida << "CON ERRORES";
    }
    flujoSalida << "\n\n";

    if (!codigoGenerado.empty()) {
        flujoSalida << "[Codigo AArch64 Generado]:\n" << codigoGenerado << "\n";
    }

    if (!mapeos.empty()) {
        flujoSalida << "[Mapeos Didacticos (" << mapeos.size() << ")]:\n";
        for (const auto& mapeo : mapeos) {
            flujoSalida << "  Linea x86 " << mapeo.lineaOrigenX86 << " -> Regla [" << mapeo.reglaId << "]: "
               << mapeo.explicacionCorta << "\n";
            if (!mapeo.codigoOrigen.empty() && !mapeo.codigoDestino.empty()) {
                flujoSalida << "    Origen:  \"" << mapeo.codigoOrigen << "\"\n";
                flujoSalida << "    Destino: \"" << mapeo.codigoDestino << "\"\n";
            }
        }
        flujoSalida << "\n";
    }

    if (!diagnosticos.empty()) {
        flujoSalida << "[Diagnosticos (" << diagnosticos.size() << ")]:\n";
        for (const auto& diagnostico : diagnosticos) {
            flujoSalida << "  " << diagnostico.formatear() << "\n";
        }
    }

    return flujoSalida.str();
}

static void volcarInstruccionOrigen(const Instruccion& instruccion, std::ostream& flujoSalida) {
    flujoSalida << "  Linea " << instruccion.numeroLinea << ": ";
    if (instruccion.esEtiquetaPura()) {
        flujoSalida << "[ETIQUETA] " << instruccion.etiqueta << ":\n";
        return;
    }

    flujoSalida << "[" << codigoOperacionATexto(instruccion.codigoOperacion) << "]";
    if (instruccion.tieneEtiqueta()) {
        flujoSalida << " (Etiqueta: " << instruccion.etiqueta << ")";
    }
    if (instruccion.cantidadOperandos() > 0) {
        flujoSalida << " Operandos: ";
    }
    for (size_t indice = 0; indice < instruccion.cantidadOperandos(); ++indice) {
        if (indice > 0) {
            flujoSalida << ", ";
        }
        const Operando& operando = instruccion.operando(indice);
        flujoSalida << "[" << tipoOperandoATexto(operando.tipo) << ": " << operando.valor << "]";
    }
    flujoSalida << "\n";
}

static void volcarInstruccionDestino(const InstruccionAArch64& instruccion, std::ostream& flujoSalida) {
    // La linea mostrada es la del programa x86-64 que origino la instruccion.
    flujoSalida << "  Linea " << instruccion.lineaOrigen << ": ";
    if (instruccion.esEtiquetaPura()) {
        flujoSalida << "[ETIQUETA] " << instruccion.etiqueta << ":\n";
        return;
    }

    flujoSalida << "[" << codigoOperacionAArch64ATexto(instruccion.codigoOperacion) << "] "
                << instruccion.emitirTexto();
    if (!instruccion.reglaId.empty()) {
        flujoSalida << " (Regla: " << instruccion.reglaId << ")";
    }
    flujoSalida << "\n";
}

std::string ResultadoTraduccion::volcadoIR() const {
    std::stringstream flujoSalida;
    flujoSalida << "=== Volcado de Representacion Intermedia (IR) ===\n\n";

    flujoSalida << "[IR x86-64 de Entrada (AST)]:\n";
    if (irOrigen.empty()) {
        flujoSalida << "  (sin instrucciones de entrada registradas)\n";
    }
    for (const auto& instruccionOrigen : irOrigen) {
        volcarInstruccionOrigen(instruccionOrigen, flujoSalida);
    }

    flujoSalida << "\n[IR AArch64 de Destino]:\n";
    if (irDestino.empty()) {
        flujoSalida << "  (sin instrucciones de destino emitidas)\n";
    }
    for (const auto& instruccionDestino : irDestino) {
        volcarInstruccionDestino(instruccionDestino, flujoSalida);
    }

    return flujoSalida.str();
}

std::string ResultadoTraduccion::explicacionesFormateadas() const {
    std::stringstream flujoSalida;
    flujoSalida << "=== Explicaciones Didacticas de Traduccion ===\n";
    if (mapeos.empty()) {
        flujoSalida << "(No hay mapeos didacticos disponibles)\n";
        return flujoSalida.str();
    }

    for (const auto& mapeo : mapeos) {
        flujoSalida << "Linea x86 " << mapeo.lineaOrigenX86 << " -> Regla [" << mapeo.reglaId << "]: "
           << mapeo.explicacionCorta << "\n";
        if (!mapeo.codigoOrigen.empty() && !mapeo.codigoDestino.empty()) {
            flujoSalida << "  x86-64:  \"" << mapeo.codigoOrigen << "\"\n";
            flujoSalida << "  AArch64: \"" << mapeo.codigoDestino << "\"\n";
        }
    }

    return flujoSalida.str();
}

