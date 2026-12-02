#include "preguntas_evaluacion.hpp"
#include <fstream>
#include <stdexcept>

static std::string recortar(const std::string& texto) {
    size_t inicio = texto.find_first_not_of(" \t\r");
    if (inicio == std::string::npos) {
        return "";
    }
    size_t fin = texto.find_last_not_of(" \t\r");
    return texto.substr(inicio, fin - inicio + 1);
}

// Convierte la secuencia de dos caracteres \n en un salto de linea real.
static std::string restaurarSaltosDeLinea(const std::string& texto) {
    std::string resultado;
    for (size_t indice = 0; indice < texto.size(); ++indice) {
        bool esSecuenciaDeSalto = texto[indice] == '\\' && indice + 1 < texto.size() && texto[indice + 1] == 'n';
        if (esSecuenciaDeSalto) {
            resultado += '\n';
            indice++;
        } else {
            resultado += texto[indice];
        }
    }
    return resultado;
}

static void asignarCampo(PreguntaDeEvaluacion& pregunta, const std::string& clave, const std::string& valor,
                         int numeroDeLinea) {
    if (clave == "id") {
        pregunta.id = valor;
    } else if (clave == "categoria") {
        pregunta.categoria = valor;
    } else if (clave == "pregunta") {
        pregunta.pregunta = valor;
    } else if (clave == "esperado") {
        pregunta.esperado = valor;
    } else if (clave == "programa") {
        pregunta.programa = restaurarSaltosDeLinea(valor) + "\n";
    } else if (clave == "linea") {
        pregunta.linea = std::stoi(valor);
    } else if (clave == "documento") {
        pregunta.documento = valor;
    } else if (clave == "seccion") {
        pregunta.seccion = valor;
    } else if (clave == "dato") {
        pregunta.datos.push_back(valor);
    } else if (clave == "ausente") {
        pregunta.ausentes.push_back(valor);
    } else {
        throw std::runtime_error("clave desconocida '" + clave + "' en la linea " + std::to_string(numeroDeLinea));
    }
}

std::vector<PreguntaDeEvaluacion> leerPreguntasDeEvaluacion(const std::filesystem::path& ruta) {
    std::ifstream archivo(ruta);
    if (!archivo.is_open()) {
        throw std::runtime_error("no se pudo leer " + ruta.string());
    }

    std::vector<PreguntaDeEvaluacion> preguntas;
    PreguntaDeEvaluacion preguntaActual;
    bool hayPreguntaAbierta = false;
    int numeroDeLinea = 0;
    std::string lineaCruda;

    while (std::getline(archivo, lineaCruda)) {
        numeroDeLinea++;
        std::string linea = recortar(lineaCruda);

        if (linea.empty()) {
            // Una linea vacia cierra el bloque de la pregunta en curso.
            if (hayPreguntaAbierta) {
                preguntas.push_back(preguntaActual);
                preguntaActual = PreguntaDeEvaluacion();
                hayPreguntaAbierta = false;
            }
            continue;
        }
        if (linea[0] == '#') {
            continue;
        }

        size_t separador = linea.find(':');
        if (separador == std::string::npos) {
            throw std::runtime_error("falta 'clave: valor' en la linea " + std::to_string(numeroDeLinea));
        }
        std::string clave = recortar(linea.substr(0, separador));
        std::string valor = recortar(linea.substr(separador + 1));
        asignarCampo(preguntaActual, clave, valor, numeroDeLinea);
        hayPreguntaAbierta = true;
    }

    if (hayPreguntaAbierta) {
        preguntas.push_back(preguntaActual);
    }
    return preguntas;
}

static std::string aMinusculasAscii(const std::string& texto) {
    std::string resultado = texto;
    for (char& caracter : resultado) {
        if (caracter >= 'A' && caracter <= 'Z') {
            caracter = static_cast<char>(caracter - 'A' + 'a');
        }
    }
    return resultado;
}

// Una letra, un digito, un guion bajo o un byte de un caracter acentuado forman parte de una palabra.
static bool esParteDePalabra(char caracter) {
    bool esLetra = (caracter >= 'a' && caracter <= 'z') || (caracter >= 'A' && caracter <= 'Z');
    bool esDigito = caracter >= '0' && caracter <= '9';
    bool esByteDeCaracterAcentuado = static_cast<unsigned char>(caracter) >= 0x80;
    return esLetra || esDigito || caracter == '_' || esByteDeCaracterAcentuado;
}

bool mencionaElTermino(const std::string& textoOriginal, const std::string& terminoOriginal) {
    std::string texto = aMinusculasAscii(textoOriginal);
    std::string termino = aMinusculasAscii(terminoOriginal);

    size_t posicion = texto.find(termino);
    while (posicion != std::string::npos) {
        size_t fin = posicion + termino.size();
        bool empiezaPalabra = posicion == 0 || !esParteDePalabra(texto[posicion - 1]);
        bool terminaPalabra = fin == texto.size() || !esParteDePalabra(texto[fin]);
        if (empiezaPalabra && terminaPalabra) {
            return true;
        }
        posicion = texto.find(termino, posicion + 1);
    }
    return false;
}
