#include "medicion_recuperacion.hpp"
#include "compositor_consulta.hpp"
#include "contexto_de_linea.hpp"
#include "traductor.hpp"

std::vector<FragmentoRecuperado> fragmentosParaLaPregunta(const Recuperador& recuperador,
                                                          const PreguntaDeEvaluacion& pregunta) {
    std::string lineaSeleccionada;
    if (!pregunta.programa.empty()) {
        ResultadoTraduccion resultado = Traductor::traducir(pregunta.programa);
        lineaSeleccionada = describirLineaTraducida(resultado, pregunta.linea);
    }
    return prepararConsulta(recuperador, pregunta.pregunta, lineaSeleccionada).fragmentos;
}

size_t posicionDeLaSeccionCitada(const PreguntaDeEvaluacion& pregunta,
                                 const std::vector<FragmentoRecuperado>& fragmentos) {
    for (size_t indice = 0; indice < fragmentos.size(); ++indice) {
        const Fragmento& fragmento = fragmentos[indice].fragmento;
        if (fragmento.documento == pregunta.documento && fragmento.titulo == pregunta.seccion) {
            return indice + 1;
        }
    }
    return 0;
}

bool losPrimerosContienenLosDatos(const PreguntaDeEvaluacion& pregunta,
                                  const std::vector<FragmentoRecuperado>& fragmentos, size_t cuantosFragmentos) {
    std::string textoReunido;
    for (size_t indice = 0; indice < fragmentos.size() && indice < cuantosFragmentos; ++indice) {
        const Fragmento& fragmento = fragmentos[indice].fragmento;
        textoReunido += fragmento.ruta + "\n" + fragmento.texto + "\n";
    }
    for (const std::string& dato : pregunta.datos) {
        if (!mencionaElTermino(textoReunido, dato)) {
            return false;
        }
    }
    return true;
}
