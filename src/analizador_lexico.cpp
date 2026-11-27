#include "analizador_lexico.hpp"
#include "tabla_registros.hpp"
#include "texto.hpp"

Token::Token(TipoToken tipoToken, const std::string& valorTexto, int linea, int columnaInicial)
    : tipo(tipoToken), texto(valorTexto), numeroLinea(linea), columna(columnaInicial) {
}

bool Token::es(TipoToken tipoEsperado) const {
    return tipo == tipoEsperado;
}

// Tipo de token de un simbolo de un solo caracter. Cualquier otro caracter es Desconocido.
static TipoToken tipoDeSimbolo(char caracter) {
    switch (caracter) {
        case ',':
            return TipoToken::Coma;
        case ':':
            return TipoToken::DosPuntos;
        case '[':
            return TipoToken::CorcheteAbre;
        case ']':
            return TipoToken::CorcheteCierra;
        case '+':
            return TipoToken::Mas;
        case '-':
            return TipoToken::Menos;
        default:
            return TipoToken::Desconocido;
    }
}

static bool esInicioDeIdentificador(char caracter) {
    return esLetra(caracter) || caracter == '_';
}

static bool esParteDeIdentificador(char caracter) {
    return esLetra(caracter) || esDigito(caracter) || caracter == '_';
}

// Un numero empieza con un digito, o con un signo pegado a un digito ("-8", "+5").
static bool empiezaNumero(const std::string& textoLinea, size_t indice) {
    char caracter = textoLinea[indice];
    if (esDigito(caracter)) {
        return true;
    }

    bool esSigno = caracter == '+' || caracter == '-';
    bool haySiguienteCaracter = indice + 1 < textoLinea.size();
    return esSigno && haySiguienteCaracter && esDigito(textoLinea[indice + 1]);
}

// Lee un numero decimal o hexadecimal (prefijo 0x) y deja el indice despues de su ultimo digito.
static std::string leerNumero(const std::string& textoLinea, size_t& indice) {
    size_t inicioNumero = indice;
    if (textoLinea[indice] == '+' || textoLinea[indice] == '-') {
        indice++;
    }

    bool tienePrefijoHexadecimal = indice + 1 < textoLinea.size() && textoLinea[indice] == '0' &&
                                   (textoLinea[indice + 1] == 'x' || textoLinea[indice + 1] == 'X');
    if (tienePrefijoHexadecimal) {
        indice += 2;
        while (indice < textoLinea.size() && esDigitoHexadecimal(textoLinea[indice])) {
            indice++;
        }
    } else {
        while (indice < textoLinea.size() && esDigito(textoLinea[indice])) {
            indice++;
        }
    }

    return textoLinea.substr(inicioNumero, indice - inicioNumero);
}

// Lee un mnemonico, un registro o una etiqueta y deja el indice despues de su ultimo caracter.
static std::string leerIdentificador(const std::string& textoLinea, size_t& indice) {
    size_t inicioIdentificador = indice;
    while (indice < textoLinea.size() && esParteDeIdentificador(textoLinea[indice])) {
        indice++;
    }
    return textoLinea.substr(inicioIdentificador, indice - inicioIdentificador);
}

std::vector<Token> AnalizadorLexico::tokenizarLinea(const std::string& textoLinea, int numeroLinea) {
    std::vector<Token> tokens;
    size_t indice = 0;

    while (indice < textoLinea.size()) {
        char caracterActual = textoLinea[indice];

        if (esEspacio(caracterActual)) {
            indice++;
            continue;
        }

        // Un comentario empieza en ';' y ocupa el resto de la linea.
        if (caracterActual == ';') {
            break;
        }

        int columnaActual = static_cast<int>(indice) + 1;

        // El numero se comprueba antes que los simbolos: "-8" es un inmediato, no un Menos seguido de 8.
        if (empiezaNumero(textoLinea, indice)) {
            std::string literalInmediato = leerNumero(textoLinea, indice);
            tokens.push_back(Token(TipoToken::Inmediato, literalInmediato, numeroLinea, columnaActual));
            continue;
        }

        if (esInicioDeIdentificador(caracterActual)) {
            std::string palabra = leerIdentificador(textoLinea, indice);
            // Los subregistros (eax, al) tambien son tokens Registro: los rechaza despues el validador.
            if (esRegistroX86Cualquiera(palabra)) {
                tokens.push_back(Token(TipoToken::Registro, normalizarNombreRegistro(palabra), numeroLinea, columnaActual));
            } else {
                tokens.push_back(Token(TipoToken::Identificador, palabra, numeroLinea, columnaActual));
            }
            continue;
        }

        std::string simbolo(1, caracterActual);
        tokens.push_back(Token(tipoDeSimbolo(caracterActual), simbolo, numeroLinea, columnaActual));
        indice++;
    }

    return tokens;
}
