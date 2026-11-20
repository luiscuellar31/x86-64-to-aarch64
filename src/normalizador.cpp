#include "normalizador.hpp"
#include "texto.hpp"
#include <sstream>

LineaNormalizada::LineaNormalizada(int lineaOriginal, const std::string& textoNormalizado)
    : numeroLineaOriginal(lineaOriginal), contenido(textoNormalizado) {
}

static std::string recortarEspacios(const std::string& texto) {
    if (texto.empty()) {
        return "";
    }

    size_t inicio = 0;
    while (inicio < texto.size() && esEspacio(texto[inicio])) {
        inicio++;
    }

    if (inicio >= texto.size()) {
        return "";
    }

    size_t fin = texto.size() - 1;
    while (fin > inicio && esEspacio(texto[fin])) {
        fin--;
    }

    return texto.substr(inicio, fin - inicio + 1);
}

std::string Normalizador::normalizarLinea(const std::string& lineaCruda) {
    // Un comentario empieza en ';' y llega hasta el final de la linea.
    size_t posicionComentario = lineaCruda.find(';');
    std::string sinComentario = lineaCruda;
    if (posicionComentario != std::string::npos) {
        sinComentario = lineaCruda.substr(0, posicionComentario);
    }

    return recortarEspacios(sinComentario);
}

std::vector<LineaNormalizada> Normalizador::normalizarCodigo(const std::string& codigoFuente) {
    std::vector<LineaNormalizada> lineasResultado;

    // Algunos editores anteponen la marca BOM de UTF-8; no forma parte del programa.
    const std::string marcaBom = "\xEF\xBB\xBF";
    size_t inicioDelCodigo = 0;
    if (codigoFuente.compare(0, marcaBom.size(), marcaBom) == 0) {
        inicioDelCodigo = marcaBom.size();
    }

    std::stringstream flujoLineas(codigoFuente.substr(inicioDelCodigo));
    std::string lineaActual;
    int numeroLinea = 1;

    while (std::getline(flujoLineas, lineaActual)) {
        std::string lineaNormalizada = normalizarLinea(lineaActual);
        if (!lineaNormalizada.empty()) {
            lineasResultado.push_back(LineaNormalizada(numeroLinea, lineaNormalizada));
        }
        numeroLinea++;
    }

    return lineasResultado;
}
