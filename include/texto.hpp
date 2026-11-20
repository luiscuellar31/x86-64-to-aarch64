#ifndef TEXTO_HPP
#define TEXTO_HPP

#include <string>

/**
 * @brief Utilidades de texto compartidas por las etapas de analisis.
 *
 * Solo reconocen caracteres ASCII: cualquier otro byte (por ejemplo, los de una
 * letra acentuada en UTF-8) no es espacio, digito ni letra.
 */

// Devuelve una copia del texto con las letras ASCII en minusculas.
std::string aMinusculas(const std::string& texto);

bool esEspacio(char caracter);
bool esDigito(char caracter);
bool esDigitoHexadecimal(char caracter);
bool esLetra(char caracter);

#endif // TEXTO_HPP
