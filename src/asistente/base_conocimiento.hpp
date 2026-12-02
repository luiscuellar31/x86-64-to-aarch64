#ifndef BASE_CONOCIMIENTO_HPP
#define BASE_CONOCIMIENTO_HPP

#include <filesystem>
#include <string>
#include <vector>

/**
 * @brief Seccion de un documento de la base de conocimiento.
 *
 * Un documento se divide en un fragmento por encabezado. El fragmento es la unidad que el
 * asistente recupera y cita: lo bastante pequeño para ser pertinente y lo bastante grande
 * para entenderse solo.
 */
struct Fragmento {
    std::string documento; // Ruta del documento, relativa a la raiz del proyecto
    std::string titulo;    // Encabezado del fragmento, sin las almohadillas
    std::string ruta;      // Encabezados que lo contienen y el suyo, separados por " > "
    std::string texto;     // Contenido hasta el siguiente encabezado, sin el propio titulo
};

/**
 * @brief Divide un documento Markdown en un fragmento por encabezado.
 *
 * Una linea con almohadilla dentro de un bloque de codigo no es un encabezado. Los
 * encabezados sin contenido propio, que solo agrupan subsecciones, no producen fragmento.
 */
std::vector<Fragmento> dividirEnFragmentos(const std::string& documento, const std::string& markdown);

/**
 * @brief Rutas de los documentos enlazados desde las tablas del indice, tal como estan escritas en el.
 *
 * El indice es la unica lista de lo que forma la base: no existe otra que mantener a la par.
 */
std::vector<std::string> documentosEnlazadosEnElIndice(const std::string& markdownDelIndice);

/**
 * @brief Lee el indice y los documentos que enumera y devuelve todos sus fragmentos.
 * @param raizDelProyecto Carpeta que contiene docs/conocimiento/INDICE.md.
 * @throws std::runtime_error si el indice o alguno de sus documentos no puede leerse.
 */
std::vector<Fragmento> cargarBaseDeConocimiento(const std::filesystem::path& raizDelProyecto);

#endif // BASE_CONOCIMIENTO_HPP
