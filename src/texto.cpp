#include "texto.hpp"
#include <cctype>

// Las funciones de <cctype> exigen un valor de unsigned char: con un char negativo, como los
// bytes de una letra acentuada en UTF-8, su comportamiento no esta definido. La conversion
// se hace aqui para no repetirla en cada llamada.

std::string aMinusculas(const std::string& texto) {
    std::string resultado = "";
    for (char caracter : texto) {
        resultado += static_cast<char>(std::tolower(static_cast<unsigned char>(caracter)));
    }
    return resultado;
}

bool esEspacio(char caracter) {
    return std::isspace(static_cast<unsigned char>(caracter)) != 0;
}

bool esDigito(char caracter) {
    return std::isdigit(static_cast<unsigned char>(caracter)) != 0;
}

bool esDigitoHexadecimal(char caracter) {
    return std::isxdigit(static_cast<unsigned char>(caracter)) != 0;
}

bool esLetra(char caracter) {
    return std::isalpha(static_cast<unsigned char>(caracter)) != 0;
}
