#include "analizador_sintactico.hpp"
#include "texto.hpp"

// Operando leido junto con la causa de su rechazo, para elegir el diagnostico correcto.
struct OperandoAnalizado {
    Operando operando;
    // Verdadero si se rechazo por un numero incompleto o que no cabe en int64_t.
    bool literalInvalido;
};

static OperandoAnalizado rechazarMemoriaInvalida(const std::vector<Token>& tokens, size_t& indice) {
    while (indice < tokens.size() && !tokens[indice].es(TipoToken::CorcheteCierra)) {
        indice++;
    }
    if (indice < tokens.size() && tokens[indice].es(TipoToken::CorcheteCierra)) {
        indice++;
    }
    return {Operando(TipoOperando::Desconocido, "["), false};
}

// Lee el desplazamiento con signo de un operando de memoria y devuelve su literal, ej. "-8".
// Devuelve una cadena vacia si la forma no es valida.
static std::string leerLiteralDesplazamiento(const std::vector<Token>& tokens, size_t& indice) {
    if (indice >= tokens.size()) {
        return "";
    }
    const Token& primerToken = tokens[indice];

    // Signo separado del numero: [rbp - 8]
    if (primerToken.es(TipoToken::Mas) || primerToken.es(TipoToken::Menos)) {
        indice++;
        if (indice >= tokens.size() || !tokens[indice].es(TipoToken::Inmediato)) {
            return "";
        }
        // Un segundo signo, como en [rbp - -8], no se admite.
        const std::string& magnitud = tokens[indice].texto;
        if (magnitud.empty() || magnitud[0] == '+' || magnitud[0] == '-') {
            return "";
        }
        indice++;
        return primerToken.texto + magnitud;
    }

    // Signo unido al numero: [rbp-8]. Sin signo, como en [rbp 8], no es un desplazamiento.
    if (primerToken.es(TipoToken::Inmediato)) {
        const std::string& literal = primerToken.texto;
        if (literal.empty() || (literal[0] != '+' && literal[0] != '-')) {
            return "";
        }
        indice++;
        return literal;
    }

    return "";
}

static OperandoAnalizado analizarMemoria(const std::vector<Token>& tokens, size_t& indice) {
    if (indice >= tokens.size() || !tokens[indice].es(TipoToken::CorcheteAbre)) {
        return {Operando(TipoOperando::Desconocido, ""), false};
    }
    indice++;

    // Registro base. Un identificador tambien pasa, para que el validador explique por que no sirve.
    if (indice >= tokens.size()) {
        return rechazarMemoriaInvalida(tokens, indice);
    }
    const Token& base = tokens[indice];
    if (!base.es(TipoToken::Registro) && !base.es(TipoToken::Identificador)) {
        return rechazarMemoriaInvalida(tokens, indice);
    }
    std::string registroBase = base.texto;
    indice++;

    // Forma sin desplazamiento: [rbp]
    if (indice < tokens.size() && tokens[indice].es(TipoToken::CorcheteCierra)) {
        indice++;
        return {Operando::crearMemoria(registroBase, 0, 64), false};
    }

    std::string literalDesplazamiento = leerLiteralDesplazamiento(tokens, indice);
    if (literalDesplazamiento.empty()) {
        return rechazarMemoriaInvalida(tokens, indice);
    }

    if (indice >= tokens.size() || !tokens[indice].es(TipoToken::CorcheteCierra)) {
        return rechazarMemoriaInvalida(tokens, indice);
    }
    indice++;

    // Convertir con el signo incluido evita negar INT64_MIN y detecta desbordamientos.
    Operando desplazamiento = Operando::crearInmediato(literalDesplazamiento);
    if (!desplazamiento.esInmediato()) {
        return {Operando(TipoOperando::Desconocido, "["), true};
    }
    return {Operando::crearMemoria(registroBase, desplazamiento.valorNumerico, 64), false};
}

Operando AnalizadorSintactico::analizarOperandoMemoria(const std::vector<Token>& tokens, size_t& indice) {
    return analizarMemoria(tokens, indice).operando;
}

static OperandoAnalizado clasificarTokensOperando(const std::vector<Token>& tokens) {
    if (tokens.empty()) {
        return {Operando(TipoOperando::Desconocido, ""), false};
    }

    const Token& primerToken = tokens[0];
    if (primerToken.es(TipoToken::CorcheteAbre)) {
        size_t indice = 0;
        OperandoAnalizado memoria = analizarMemoria(tokens, indice);
        if (indice == tokens.size()) {
            return memoria;
        }
    } else if (tokens.size() == 1) {
        if (primerToken.es(TipoToken::Registro)) {
            return {Operando::crearRegistro(primerToken.texto), false};
        }
        if (primerToken.es(TipoToken::Inmediato)) {
            // El literal se guarda en minusculas, igual que los registros y los mnemonicos (0X1F -> 0x1f).
            Operando inmediato = Operando::crearInmediato(aMinusculas(primerToken.texto));
            bool literalInvalido = !inmediato.esInmediato();
            return {inmediato, literalInvalido};
        }
        if (primerToken.es(TipoToken::Identificador)) {
            return {Operando::crearEtiqueta(primerToken.texto), false};
        }
    }
    return {Operando(TipoOperando::Desconocido, primerToken.texto), false};
}

Operando AnalizadorSintactico::clasificarOperando(const std::string& textoOperando) {
    return clasificarTokensOperando(AnalizadorLexico::tokenizarLinea(textoOperando, 1)).operando;
}

static std::vector<Token> leerTokensOperando(const std::vector<Token>& tokens, size_t& indice) {
    size_t inicioOperando = indice;
    int profundidadCorchetes = 0;
    while (indice < tokens.size()) {
        if (tokens[indice].es(TipoToken::Coma) && profundidadCorchetes == 0) {
            break;
        }
        if (tokens[indice].es(TipoToken::CorcheteAbre)) {
            profundidadCorchetes++;
        } else if (tokens[indice].es(TipoToken::CorcheteCierra)) {
            profundidadCorchetes--;
        }
        indice++;
    }
    return std::vector<Token>(tokens.begin() + inicioOperando, tokens.begin() + indice);
}

static Diagnostico crearErrorOperando(bool literalInvalido, int numeroLinea) {
    if (literalInvalido) {
        return Diagnostico::crearError(CodigosDiagnostico::kInmediatoInvalido, numeroLinea,
                                      "literal inmediato invalido o fuera del rango de int64_t");
    }
    return Diagnostico::crearError(CodigosDiagnostico::kSintaxisInvalida, numeroLinea,
                                  "se esperaba un operando completo; revise comas, corchetes y signos");
}

// Si la linea empieza con "nombre:", devuelve el nombre y deja el indice despues de los dos puntos.
static std::string leerEtiquetaInicial(const std::vector<Token>& tokens, size_t& indice) {
    bool empiezaConEtiqueta = tokens.size() >= 2 && tokens[0].es(TipoToken::Identificador) &&
                              tokens[1].es(TipoToken::DosPuntos);
    if (!empiezaConEtiqueta) {
        return "";
    }
    indice = 2;
    return tokens[0].texto;
}

// Agrega a la instruccion los operandos separados por comas. Se detiene en el primer error.
static void leerOperandos(const std::vector<Token>& tokens, size_t& indice, Instruccion& instruccion) {
    // Cada campo entre comas debe contener exactamente un operando completo.
    while (indice < tokens.size()) {
        std::vector<Token> tokensOperando = leerTokensOperando(tokens, indice);
        OperandoAnalizado analizado = clasificarTokensOperando(tokensOperando);
        instruccion.agregarOperando(analizado.operando);
        if (analizado.operando.tipo == TipoOperando::Desconocido) {
            instruccion.errorSintactico = crearErrorOperando(analizado.literalInvalido, instruccion.numeroLinea);
            return;
        }

        if (indice < tokens.size() && tokens[indice].es(TipoToken::Coma)) {
            indice++;
            if (indice >= tokens.size()) {
                instruccion.errorSintactico = Diagnostico::crearError(
                    CodigosDiagnostico::kSintaxisInvalida, instruccion.numeroLinea,
                    "falta un operando despues de la coma");
                return;
            }
        }
    }
}

Instruccion AnalizadorSintactico::analizarTokens(const std::vector<Token>& tokens) {
    if (tokens.empty()) {
        return Instruccion(CodigoOperacion::Desconocido, 1);
    }

    int numeroLinea = tokens[0].numeroLinea;
    size_t indice = 0;
    std::string etiqueta = leerEtiquetaInicial(tokens, indice);

    // Linea que solo define una etiqueta
    bool soloHayEtiqueta = !etiqueta.empty() && indice >= tokens.size();
    if (soloHayEtiqueta) {
        Instruccion instruccionEtiqueta(CodigoOperacion::Etiqueta, numeroLinea);
        instruccionEtiqueta.etiqueta = etiqueta;
        return instruccionEtiqueta;
    }

    const Token& tokenMnemonico = tokens[indice];
    if (!tokenMnemonico.es(TipoToken::Identificador)) {
        Instruccion invalida(CodigoOperacion::Desconocido, numeroLinea);
        // La etiqueta ya quedo definida: sin ella, cada salto hacia aqui daria un segundo error falso.
        invalida.etiqueta = etiqueta;
        invalida.errorSintactico = Diagnostico::crearError(
            CodigosDiagnostico::kSintaxisInvalida, numeroLinea, "se esperaba un mnemonico o una etiqueta valida");
        return invalida;
    }

    std::string mnemonico = aMinusculas(tokenMnemonico.texto);
    Instruccion instruccion(textoACodigoOperacion(mnemonico), numeroLinea);
    instruccion.etiqueta = etiqueta;
    instruccion.mnemonico = mnemonico;
    indice++;

    // Un token pegado al mnemonico, como en "mov[rbp], rax", empieza justo en la columna donde este termina.
    int columnaTrasMnemonico = tokenMnemonico.columna + static_cast<int>(tokenMnemonico.texto.size());
    if (indice < tokens.size() && tokens[indice].columna <= columnaTrasMnemonico) {
        instruccion.errorSintactico = Diagnostico::crearError(
            CodigosDiagnostico::kSintaxisInvalida, numeroLinea,
            "el mnemonico y sus operandos requieren un espacio separador");
        return instruccion;
    }

    leerOperandos(tokens, indice, instruccion);
    return instruccion;
}

Instruccion AnalizadorSintactico::analizarLinea(const LineaNormalizada& linea) {
    std::vector<Token> tokens = AnalizadorLexico::tokenizarLinea(linea.contenido, linea.numeroLineaOriginal);
    return analizarTokens(tokens);
}

Instruccion AnalizadorSintactico::analizarTexto(const std::string& textoLinea, int numeroLinea) {
    std::string normalizado = Normalizador::normalizarLinea(textoLinea);
    if (normalizado.empty()) {
        return Instruccion(CodigoOperacion::Desconocido, numeroLinea);
    }
    return analizarLinea(LineaNormalizada(numeroLinea, normalizado));
}

std::vector<Instruccion> AnalizadorSintactico::analizarPrograma(const std::string& codigoFuente) {
    std::vector<Instruccion> instrucciones;
    std::vector<LineaNormalizada> lineasNormalizadas = Normalizador::normalizarCodigo(codigoFuente);

    for (const auto& linea : lineasNormalizadas) {
        instrucciones.push_back(analizarLinea(linea));
    }

    return instrucciones;
}
