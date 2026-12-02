#ifndef CALIFICACION_RESPUESTA_HPP
#define CALIFICACION_RESPUESTA_HPP

#include "preguntas_evaluacion.hpp"
#include <string>
#include <vector>

// Criterio automatico con el que se califica la respuesta de un modelo a una pregunta de
// evaluacion. Es un criterio minimo: comprueba que un dato aparece o que el modelo declina,
// no que la explicacion sea buena.

/**
 * @brief Lo que hizo el modelo: "declinar", "aclarar" o "responder".
 *
 * Declinar y pedir una aclaracion se reconocen por las frases fijas que las instrucciones
 * del asistente piden para esos casos. Cualquier otra respuesta cuenta como "responder".
 */
std::string comportamientoObservado(const std::string& respuesta);

/**
 * @brief Datos esperados de la pregunta que la respuesta no menciona.
 */
std::vector<std::string> datosQueFaltan(const PreguntaDeEvaluacion& pregunta, const std::string& respuesta);

/**
 * @brief Indica si el modelo hizo lo esperado y, cuando debia responder, menciono todos los datos.
 */
bool respuestaEsCorrecta(const PreguntaDeEvaluacion& pregunta, const std::string& respuesta);

#endif // CALIFICACION_RESPUESTA_HPP
