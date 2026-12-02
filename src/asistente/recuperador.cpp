#include "recuperador.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_set>

// Parametros habituales de BM25.
// Cuanto tarda en saturarse la aportacion de un termino que se repite en un fragmento.
static const double kSaturacionDeFrecuencia = 1.5;
// Cuanto se penaliza a un fragmento largo: 0 no penaliza, 1 penaliza en proporcion a su longitud.
static const double kNormalizacionPorLongitud = 0.75;
// Los terminos de los encabezados cuentan varias veces: el titulo resume de que trata el fragmento.
static const int kPesoDelTitulo = 3;

// Palabras que aparecen en casi cualquier pregunta o fragmento y no ayudan a distinguirlos.
static const std::unordered_set<std::string> kPalabrasVacias = {
    "al", "como", "con", "cual", "cuales", "cuando", "cuanta", "cuantas", "cuanto", "cuantos", "de", "del",
    "donde", "el", "ella", "en", "entre", "es", "esa", "ese", "eso", "esta", "este", "esto", "ha", "hay",
    "la", "las", "le", "lo", "los", "mas", "me", "mi", "no", "nos", "para", "pero", "por", "porque",
    "puede", "pueden", "puedes", "puedo", "que", "quien", "se", "ser", "si", "sin", "sobre", "son", "su",
    "sus", "tambien", "tiene", "un", "una", "uno", "unos", "unas", "ya", "yo"
};

// Las vocales acentuadas y la eñe ocupan dos bytes en UTF-8, el primero de los cuales es 0xC3.
// Devuelve la letra sin acento, o 0 si el segundo byte no corresponde a ninguna de ellas.
static char letraSinAcento(unsigned char segundoByte) {
    switch (segundoByte) {
        case 0xA1: case 0x81: return 'a'; // á Á
        case 0xA9: case 0x89: return 'e'; // é É
        case 0xAD: case 0x8D: return 'i'; // í Í
        case 0xB3: case 0x93: return 'o'; // ó Ó
        case 0xBA: case 0x9A: return 'u'; // ú Ú
        case 0xBC: case 0x9C: return 'u'; // ü Ü
        case 0xB1: case 0x91: return 'n'; // ñ Ñ
        default: return 0;
    }
}

static bool esLetraODigito(char caracter) {
    bool esMinuscula = caracter >= 'a' && caracter <= 'z';
    bool esDigito = caracter >= '0' && caracter <= '9';
    return esMinuscula || esDigito || caracter == '_';
}

static bool esUnSoloDigito(const std::string& termino) {
    return termino.size() == 1 && termino[0] >= '0' && termino[0] <= '9';
}

std::vector<std::string> extraerTerminos(const std::string& texto) {
    // Primero se deja el texto en minusculas ASCII; cualquier otro caracter pasa a ser un separador.
    std::string normalizado;
    for (size_t indice = 0; indice < texto.size(); ++indice) {
        unsigned char byte = static_cast<unsigned char>(texto[indice]);
        if (byte == 0xC3 && indice + 1 < texto.size()) {
            char letra = letraSinAcento(static_cast<unsigned char>(texto[indice + 1]));
            if (letra != 0) {
                normalizado += letra;
                indice++;
                continue;
            }
        }
        if (byte >= 'A' && byte <= 'Z') {
            normalizado += static_cast<char>(byte - 'A' + 'a');
        } else if (esLetraODigito(static_cast<char>(byte))) {
            normalizado += static_cast<char>(byte);
        } else {
            normalizado += ' ';
        }
    }

    std::vector<std::string> terminos;
    std::string terminoActual;
    normalizado += ' ';
    for (char caracter : normalizado) {
        if (caracter != ' ') {
            terminoActual += caracter;
            continue;
        }
        // Una letra suelta no distingue nada; un digito suelto si puede importar, como el 8 de "sub rsp, 8".
        bool esLetraSuelta = terminoActual.size() == 1 && !esUnSoloDigito(terminoActual);
        bool esPalabraVacia = kPalabrasVacias.find(terminoActual) != kPalabrasVacias.end();
        if (!terminoActual.empty() && !esLetraSuelta && !esPalabraVacia) {
            terminos.push_back(terminoActual);
        }
        terminoActual.clear();
    }
    return terminos;
}

Recuperador::Recuperador(const std::vector<Fragmento>& fragmentosDeLaBase)
    : fragmentos(fragmentosDeLaBase), mediaDeTerminosPorFragmento(0) {
    double totalDeTerminos = 0;
    for (const Fragmento& fragmento : fragmentos) {
        std::unordered_map<std::string, int> frecuencias;
        double cantidadDeTerminos = 0;

        for (const std::string& termino : extraerTerminos(fragmento.ruta)) {
            frecuencias[termino] += kPesoDelTitulo;
            cantidadDeTerminos += kPesoDelTitulo;
        }
        for (const std::string& termino : extraerTerminos(fragmento.texto)) {
            frecuencias[termino]++;
            cantidadDeTerminos++;
        }

        for (const auto& entrada : frecuencias) {
            fragmentosQueLoContienen[entrada.first]++;
        }
        frecuenciasPorFragmento.push_back(frecuencias);
        terminosPorFragmento.push_back(cantidadDeTerminos);
        totalDeTerminos += cantidadDeTerminos;
    }
    if (!fragmentos.empty()) {
        mediaDeTerminosPorFragmento = totalDeTerminos / static_cast<double>(fragmentos.size());
    }
}

double Recuperador::puntuar(size_t indiceDeFragmento, const std::vector<std::string>& terminosDeLaPregunta) const {
    const std::unordered_map<std::string, int>& frecuencias = frecuenciasPorFragmento[indiceDeFragmento];
    double longitudRelativa = terminosPorFragmento[indiceDeFragmento] / mediaDeTerminosPorFragmento;
    double totalDeFragmentos = static_cast<double>(fragmentos.size());

    double puntuacion = 0;
    for (const std::string& termino : terminosDeLaPregunta) {
        auto frecuencia = frecuencias.find(termino);
        if (frecuencia == frecuencias.end()) {
            continue;
        }
        double vecesEnElFragmento = static_cast<double>(frecuencia->second);
        double fragmentosConElTermino = static_cast<double>(fragmentosQueLoContienen.at(termino));

        // Un termino presente en pocos fragmentos distingue mas que uno presente en casi todos.
        double rareza = std::log(1.0 + (totalDeFragmentos - fragmentosConElTermino + 0.5) /
                                           (fragmentosConElTermino + 0.5));
        // Repetir el termino suma cada vez menos, y un fragmento largo necesita mas repeticiones.
        double penalizacionPorLongitud = 1.0 - kNormalizacionPorLongitud +
                                         kNormalizacionPorLongitud * longitudRelativa;
        double aportacion = vecesEnElFragmento * (kSaturacionDeFrecuencia + 1.0) /
                            (vecesEnElFragmento + kSaturacionDeFrecuencia * penalizacionPorLongitud);
        puntuacion += rareza * aportacion;
    }
    return puntuacion;
}

static bool puntuaMas(const FragmentoRecuperado& primero, const FragmentoRecuperado& segundo) {
    return primero.puntuacion > segundo.puntuacion;
}

ResultadoDeBusqueda Recuperador::buscar(const std::string& pregunta, size_t maximoDeFragmentos) const {
    ResultadoDeBusqueda resultado;

    // Cada termino de la pregunta cuenta una vez, aunque se repita en ella.
    std::vector<std::string> terminosDeLaPregunta;
    for (const std::string& termino : extraerTerminos(pregunta)) {
        bool yaIncluido = std::find(terminosDeLaPregunta.begin(), terminosDeLaPregunta.end(), termino) !=
                          terminosDeLaPregunta.end();
        if (yaIncluido) {
            continue;
        }
        terminosDeLaPregunta.push_back(termino);
        if (fragmentosQueLoContienen.find(termino) == fragmentosQueLoContienen.end()) {
            resultado.terminosDesconocidos.push_back(termino);
        }
    }

    for (size_t indice = 0; indice < fragmentos.size(); ++indice) {
        double puntuacion = puntuar(indice, terminosDeLaPregunta);
        if (puntuacion > 0) {
            resultado.fragmentos.push_back({fragmentos[indice], puntuacion});
        }
    }

    // La ordenacion estable deja los empates en el orden de la base: el resultado es siempre el mismo.
    std::stable_sort(resultado.fragmentos.begin(), resultado.fragmentos.end(), puntuaMas);
    if (resultado.fragmentos.size() > maximoDeFragmentos) {
        resultado.fragmentos.resize(maximoDeFragmentos);
    }
    return resultado;
}
