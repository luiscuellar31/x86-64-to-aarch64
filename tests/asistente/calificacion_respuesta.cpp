#include "calificacion_respuesta.hpp"
#include "compositor_consulta.hpp"

// Las frases fijas se buscan sin su punto final y sin distinguir mayusculas en las letras ASCII:
// un modelo que escribe la frase dentro de otra oracion tambien esta declinando.
static std::string sinPuntoFinalYEnMinusculas(const std::string& frase) {
    std::string resultado = frase;
    if (!resultado.empty() && resultado.back() == '.') {
        resultado.pop_back();
    }
    for (char& caracter : resultado) {
        if (caracter >= 'A' && caracter <= 'Z') {
            caracter = static_cast<char>(caracter - 'A' + 'a');
        }
    }
    return resultado;
}

static bool contieneLaFrase(const std::string& respuesta, const std::string& fraseFija) {
    std::string respuestaNormalizada = sinPuntoFinalYEnMinusculas(respuesta);
    std::string fraseNormalizada = sinPuntoFinalYEnMinusculas(fraseFija);
    return respuestaNormalizada.find(fraseNormalizada) != std::string::npos;
}

std::string comportamientoObservado(const std::string& respuesta) {
    if (contieneLaFrase(respuesta, kRespuestaSinCobertura)) {
        return "declinar";
    }
    if (contieneLaFrase(respuesta, kRespuestaPideAclaracion)) {
        return "aclarar";
    }
    return "responder";
}

std::vector<std::string> datosQueFaltan(const PreguntaDeEvaluacion& pregunta, const std::string& respuesta) {
    std::vector<std::string> faltantes;
    for (const std::string& dato : pregunta.datos) {
        if (!mencionaElTermino(respuesta, dato)) {
            faltantes.push_back(dato);
        }
    }
    return faltantes;
}

bool respuestaEsCorrecta(const PreguntaDeEvaluacion& pregunta, const std::string& respuesta) {
    if (comportamientoObservado(respuesta) != pregunta.esperado) {
        return false;
    }
    if (pregunta.esperado == "responder") {
        return datosQueFaltan(pregunta, respuesta).empty();
    }
    return true;
}
