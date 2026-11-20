#ifndef NORMALIZADOR_HPP
#define NORMALIZADOR_HPP

#include <string>
#include <vector>

/**
 * @brief Estructura que almacena una linea normalizada y su numero de linea de origen.
 */
struct LineaNormalizada {
    int numeroLineaOriginal;
    std::string contenido;

    LineaNormalizada(int lineaOriginal, const std::string& textoNormalizado);
};

/**
 * @brief Modulo que limpia el codigo fuente x86-64 linea por linea.
 *
 * Responsabilidades:
 * - Eliminar comentarios (delimitados por ';').
 * - Recortar los espacios y tabulaciones de los extremos de cada linea.
 * - Descartar las lineas vacias conservando la numeracion de origen.
 * - Omitir la marca BOM inicial de UTF-8.
 *
 * No cambia mayusculas ni separadores: el analizador lexico reconoce los registros
 * sin distinguir mayusculas y el sintactico hace lo mismo con los mnemonicos.
 */
class Normalizador {
public:
    /**
     * @brief Quita el comentario y los espacios de los extremos de una linea.
     * @param lineaCruda Texto original de la linea.
     * @return Linea limpia, o cadena vacia si no contiene instrucciones.
     */
    static std::string normalizarLinea(const std::string& lineaCruda);

    /**
     * @brief Normaliza un archivo o bloque completo de codigo fuente.
     * @param codigoFuente Texto completo en ensamblador x86-64.
     * @return Vector de lineas utiles con su numero de linea original.
     */
    static std::vector<LineaNormalizada> normalizarCodigo(const std::string& codigoFuente);
};

#endif // NORMALIZADOR_HPP
