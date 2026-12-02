#include "medicion_recuperacion.hpp"
#include <string>

size_t posicionDeLaSeccionCitada(const PreguntaDeEvaluacion& pregunta, const ResultadoDeBusqueda& resultado) {
    for (size_t indice = 0; indice < resultado.fragmentos.size(); ++indice) {
        const Fragmento& fragmento = resultado.fragmentos[indice].fragmento;
        if (fragmento.documento == pregunta.documento && fragmento.titulo == pregunta.seccion) {
            return indice + 1;
        }
    }
    return 0;
}

bool losPrimerosContienenLosDatos(const PreguntaDeEvaluacion& pregunta, const ResultadoDeBusqueda& resultado,
                                  size_t cuantosFragmentos) {
    std::string textoReunido;
    for (size_t indice = 0; indice < resultado.fragmentos.size() && indice < cuantosFragmentos; ++indice) {
        const Fragmento& fragmento = resultado.fragmentos[indice].fragmento;
        textoReunido += fragmento.ruta + "\n" + fragmento.texto + "\n";
    }
    for (const std::string& dato : pregunta.datos) {
        if (!mencionaElTermino(textoReunido, dato)) {
            return false;
        }
    }
    return true;
}
