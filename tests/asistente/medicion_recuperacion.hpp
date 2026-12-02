#ifndef MEDICION_RECUPERACION_HPP
#define MEDICION_RECUPERACION_HPP

#include "preguntas_evaluacion.hpp"
#include "recuperador.hpp"
#include <cstddef>

// Criterios con los que se mide la busqueda frente a las preguntas de evaluacion que citan
// una seccion. Los comparten la prueba, que fija un minimo, y el informe detallado.

/**
 * @brief Posicion, contada desde 1, de la seccion citada entre los fragmentos recuperados.
 * @return 0 si la seccion no esta entre ellos.
 */
size_t posicionDeLaSeccionCitada(const PreguntaDeEvaluacion& pregunta, const ResultadoDeBusqueda& resultado);

/**
 * @brief Indica si los primeros fragmentos, juntos, mencionan todos los datos esperados.
 *
 * Es el criterio que importa para responder: el dato puede llegar al modelo desde una seccion
 * distinta de la citada, si esa otra seccion tambien lo contiene.
 */
bool losPrimerosContienenLosDatos(const PreguntaDeEvaluacion& pregunta, const ResultadoDeBusqueda& resultado,
                                  size_t cuantosFragmentos);

#endif // MEDICION_RECUPERACION_HPP
