#include "contexto_de_linea.hpp"

std::string describirLineaTraducida(const ResultadoTraduccion& resultado, int lineaX86) {
    std::string descripcion;

    const MapeoTraduccion* mapeo = resultado.buscarMapeoPorLineaX86(lineaX86);
    if (mapeo != nullptr) {
        descripcion += "Instrucción x86-64 de la línea " + std::to_string(lineaX86) + ":\n" +
                       mapeo->codigoOrigen + "\n";
        descripcion += "Traducción AArch64:\n" + mapeo->codigoDestino + "\n";
        descripcion += "Regla aplicada: " + mapeo->reglaId + "\n";
        descripcion += "Explicación de la regla: " + mapeo->explicacionCorta + "\n";

        if (!mapeo->registrosUsados.empty()) {
            std::string registros;
            for (const CorrespondenciaRegistro& correspondencia : mapeo->registrosUsados) {
                if (!registros.empty()) {
                    registros += ", ";
                }
                registros += correspondencia.registroX86 + " se representa con " + correspondencia.registroAArch64;
            }
            descripcion += "Registros: " + registros + "\n";
        }
    }

    for (const Diagnostico& diagnostico : resultado.diagnosticos) {
        if (diagnostico.numeroLinea == lineaX86) {
            descripcion += "Diagnóstico del traductor:\n" + diagnostico.formatearConAyuda() + "\n";
        }
    }
    return descripcion;
}
