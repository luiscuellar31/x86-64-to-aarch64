#include "flujo_control.hpp"

std::unordered_map<std::string, size_t> indexarEtiquetas(const std::vector<Instruccion>& instrucciones) {
    std::unordered_map<std::string, size_t> posicionDeEtiqueta;
    for (size_t posicion = 0; posicion < instrucciones.size(); ++posicion) {
        if (instrucciones[posicion].tieneEtiqueta()) {
            posicionDeEtiqueta[instrucciones[posicion].etiqueta] = posicion;
        }
    }
    return posicionDeEtiqueta;
}

std::vector<size_t> sucesoresDe(const std::vector<Instruccion>& instrucciones, size_t posicion,
                                const std::unordered_map<std::string, size_t>& posicionDeEtiqueta) {
    const Instruccion& instruccion = instrucciones[posicion];
    std::vector<size_t> sucesores;

    if (instruccion.esSalto()) {
        auto destino = posicionDeEtiqueta.find(instruccion.operando(0).valor);
        if (destino != posicionDeEtiqueta.end()) {
            sucesores.push_back(destino->second);
        }
    }

    // Tras ret o jmp la ejecucion nunca continua en la linea siguiente.
    bool continuaEnLaSiguiente = !instruccion.esInstruccion(CodigoOperacion::Ret) &&
                                 !instruccion.esInstruccion(CodigoOperacion::Jmp);
    if (continuaEnLaSiguiente && posicion + 1 < instrucciones.size()) {
        sucesores.push_back(posicion + 1);
    }
    return sucesores;
}

// Marca la posicion indicada y todo lo que puede ejecutarse a partir de ella.
static void marcarAlcanzables(const std::vector<Instruccion>& instrucciones, size_t posicionInicial,
                              const std::unordered_map<std::string, size_t>& posicionDeEtiqueta,
                              std::vector<bool>& alcanzada) {
    std::vector<size_t> pendientes = {posicionInicial};
    while (!pendientes.empty()) {
        size_t posicion = pendientes.back();
        pendientes.pop_back();
        if (alcanzada[posicion]) {
            continue;
        }
        alcanzada[posicion] = true;
        for (size_t sucesor : sucesoresDe(instrucciones, posicion, posicionDeEtiqueta)) {
            pendientes.push_back(sucesor);
        }
    }
}

std::vector<size_t> puntosDeEntrada(const std::vector<Instruccion>& instrucciones,
                                    const std::unordered_map<std::string, size_t>& posicionDeEtiqueta) {
    std::vector<size_t> entradas;
    if (instrucciones.empty()) {
        return entradas;
    }

    std::vector<bool> esEntrada(instrucciones.size(), false);
    esEntrada[0] = true;
    for (const auto& instruccion : instrucciones) {
        if (!instruccion.esLlamada()) {
            continue;
        }
        auto destino = posicionDeEtiqueta.find(instruccion.operando(0).valor);
        if (destino != posicionDeEtiqueta.end()) {
            esEntrada[destino->second] = true;
        }
    }

    std::vector<bool> alcanzada(instrucciones.size(), false);
    for (size_t posicion = 0; posicion < instrucciones.size(); ++posicion) {
        if (esEntrada[posicion]) {
            entradas.push_back(posicion);
            marcarAlcanzables(instrucciones, posicion, posicionDeEtiqueta, alcanzada);
        }
    }

    // Una etiqueta que nada alcanza puede ser una funcion pensada para llamarse desde fuera:
    // se analiza como entrada en lugar de quedar sin comprobar.
    for (size_t posicion = 0; posicion < instrucciones.size(); ++posicion) {
        if (!alcanzada[posicion] && instrucciones[posicion].tieneEtiqueta()) {
            entradas.push_back(posicion);
            marcarAlcanzables(instrucciones, posicion, posicionDeEtiqueta, alcanzada);
        }
    }
    return entradas;
}
