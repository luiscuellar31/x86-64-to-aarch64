#ifndef COMPOSITOR_CONSULTA_HPP
#define COMPOSITOR_CONSULTA_HPP

#include "recuperador.hpp"
#include <string>
#include <vector>

// Respuestas fijas del asistente. Las instrucciones piden al modelo estas mismas frases, de modo
// que una pregunta sin respuesta se reconoce por el texto y no por interpretacion.
inline const std::string kRespuestaSinCobertura = "La documentación no cubre esa pregunta.";
inline const std::string kRespuestaPideAclaracion =
    "Necesito que precises a qué instrucción, registro o línea te refieres.";

// Cuantos fragmentos acompañan a cada pregunta. Se eligio midiendo la busqueda con las
// preguntas de evaluacion.
inline const size_t kFragmentosPorConsulta = 5;

// Con una linea seleccionada, cuantos de esos fragmentos salen de buscar la pregunta junto con
// los datos de la linea. Los demas salen de buscar la pregunta sola.
inline const size_t kFragmentosDeLaPreguntaConLaLinea = 2;

// Tokens que el modelo puede dedicar a razonar antes de responder, cuando se le pide que razone.
// Sin esta cota, el modelo elegido agota el limite de salida razonando y no llega a responder.
inline const int kTokensDeRazonamiento = 512;

/**
 * @brief Los dos mensajes que recibe el modelo en una consulta.
 */
struct ConsultaAlModelo {
    std::string instrucciones; // Reglas fijas del asistente; no dependen de la pregunta
    std::string mensaje;       // Fragmentos numerados, linea seleccionada si la hay, y la pregunta
};

/**
 * @brief Reune todo lo que el modelo necesita para responder una pregunta.
 *
 * El modelo no recibe nada mas: ni conversaciones anteriores ni el programa completo.
 *
 * @param lineaSeleccionada Descripcion de la linea consultada, o texto vacio si no hay ninguna.
 * @param fragmentos Fragmentos recuperados, del mas al menos pertinente. Se numeran desde 1
 *                   para que la respuesta pueda citarlos.
 */
ConsultaAlModelo componerConsulta(const std::string& pregunta, const std::string& lineaSeleccionada,
                                  const std::vector<FragmentoRecuperado>& fragmentos);

/**
 * @brief Lo que el asistente resuelve sobre una pregunta antes de consultar al modelo.
 */
struct ConsultaPreparada {
    // Fragmentos que acompañan a la pregunta, en el orden en que el mensaje los numera desde 1.
    std::vector<FragmentoRecuperado> fragmentos;
    // false si no hay fragmentos ni linea seleccionada: no hay material con el que responder,
    // y el asistente contesta kRespuestaSinCobertura sin consultar al modelo.
    bool hayMaterial = false;
    ConsultaAlModelo consulta; // Solo tiene contenido si hay material
};

/**
 * @brief Busca los fragmentos de una pregunta y compone la consulta para el modelo.
 *
 * Con una linea seleccionada se hacen dos busquedas. Los primeros fragmentos salen de buscar la
 * pregunta junto con los datos de la linea, que nombran la regla, las instrucciones y el
 * diagnostico: sirven a preguntas como "¿por que se rechaza esto?". Los demas salen de buscar
 * la pregunta sola: los datos de la linea tienen muchas mas palabras que la pregunta, y juntos
 * decidirian ellos solos que documentacion recibe el modelo.
 *
 * Si la pregunta nombra un registro, la busqueda incluye tambien la palabra "registro": quien
 * pregunta "¿por que x0?" no la escribe, y es la que usan las secciones que lo explican.
 *
 * @param lineaSeleccionada Descripcion de la linea consultada, o texto vacio si no hay ninguna.
 */
ConsultaPreparada prepararConsulta(const Recuperador& recuperador, const std::string& pregunta,
                                   const std::string& lineaSeleccionada);

#endif // COMPOSITOR_CONSULTA_HPP
