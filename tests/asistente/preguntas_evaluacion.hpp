#ifndef PREGUNTAS_EVALUACION_HPP
#define PREGUNTAS_EVALUACION_HPP

#include <filesystem>
#include <string>
#include <vector>

/**
 * @brief Una pregunta del conjunto con el que se evaluan la busqueda y los modelos del asistente.
 */
struct PreguntaDeEvaluacion {
    std::string id;
    std::string categoria; // De "A" a "F"; su significado esta en docs/ASISTENTE_DIDACTICO.md
    std::string pregunta;
    std::string esperado;  // "responder", "aclarar" o "declinar"

    // Contexto de una traduccion concreta, para las preguntas sobre una linea.
    std::string programa;
    int linea = 0;

    // Seccion de la base donde esta la respuesta.
    std::string documento;
    std::string seccion;

    std::vector<std::string> datos;    // Lo que una respuesta correcta debe mencionar
    std::vector<std::string> ausentes; // Terminos que la base no contiene: por eso no hay respuesta
};

/**
 * @brief Lee el archivo de preguntas.
 *
 * Cada pregunta es un bloque de lineas "clave: valor" separado del siguiente por una linea
 * vacia. Las lineas que empiezan con '#' son comentarios. En "programa", la secuencia \n
 * separa las lineas del programa.
 *
 * @throws std::runtime_error si el archivo no puede leerse o una linea no tiene una clave conocida.
 */
std::vector<PreguntaDeEvaluacion> leerPreguntasDeEvaluacion(const std::filesystem::path& ruta);

#endif // PREGUNTAS_EVALUACION_HPP
