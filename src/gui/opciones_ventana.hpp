#ifndef OPCIONES_VENTANA_HPP
#define OPCIONES_VENTANA_HPP

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

// Puerto en el que llama-server escucha si no se le indica otro.
inline constexpr int kPuertoPorDefectoDelServicio = 9931;

/**
 * @brief Opciones con las que se inicia la ventana.
 */
struct OpcionesDeLaVentana {
    bool mostrarAyuda = false;
    int puertoDelAsistente = kPuertoPorDefectoDelServicio;
    std::string carpetaDeLaDocumentacion; // Vacia si no se indico ninguna
};

/**
 * @brief Resultado de analizar los argumentos con los que se inicio la ventana.
 */
struct ResultadoDeOpcionesDeLaVentana {
    bool exito = true;
    std::string mensajeError;
    OpcionesDeLaVentana opciones;
};

/**
 * @brief Analiza los argumentos de la ventana, sin el nombre del programa.
 *
 * Sigue el criterio de la herramienta de linea de comandos: nombres de opcion en ingles y
 * mensajes en español.
 */
ResultadoDeOpcionesDeLaVentana analizarOpcionesDeLaVentana(const std::vector<std::string>& argumentos);

void mostrarAyudaDeLaVentana(std::ostream& salida = std::cout);

/**
 * @brief Carpeta cuya documentacion consultara el asistente.
 *
 * Por orden: la indicada al iniciar la ventana; la del ejecutable, si junto a el esta la
 * documentacion; y la carpeta de fuentes con la que se construyo la ventana.
 *
 * @param carpetaIndicada Valor de la opcion --docs, o texto vacio si no se uso.
 */
std::filesystem::path elegirCarpetaDeLaDocumentacion(const std::string& carpetaIndicada,
                                                     const std::filesystem::path& carpetaDelEjecutable,
                                                     const std::filesystem::path& carpetaDeLasFuentes);

#endif // OPCIONES_VENTANA_HPP
