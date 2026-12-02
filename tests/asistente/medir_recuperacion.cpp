#include "base_conocimiento.hpp"
#include "medicion_recuperacion.hpp"
#include "preguntas_evaluacion.hpp"
#include "recuperador.hpp"
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

// Mide la busqueda con las preguntas de evaluacion y escribe un informe en Markdown:
// una fila por pregunta y un resumen. No usa ningun modelo.

// Hasta que posicion se busca la seccion citada.
static const size_t kFragmentosConsiderados = 10;
// Cuantos fragmentos acompañan a la pregunta que recibe el modelo.
static const size_t kFragmentosParaElModelo = 5;

static size_t contarPalabras(const std::string& texto) {
    size_t palabras = 0;
    bool dentroDePalabra = false;
    for (char caracter : texto) {
        bool esSeparador = caracter == ' ' || caracter == '\n' || caracter == '\t';
        if (!esSeparador && !dentroDePalabra) {
            palabras++;
        }
        dentroDePalabra = !esSeparador;
    }
    return palabras;
}

// Tamaño del material que acompañaria a la pregunta.
static size_t palabrasDeLosPrimeros(const ResultadoDeBusqueda& resultado, size_t cuantosFragmentos) {
    size_t palabras = 0;
    for (size_t indice = 0; indice < resultado.fragmentos.size() && indice < cuantosFragmentos; ++indice) {
        palabras += contarPalabras(resultado.fragmentos[indice].fragmento.texto);
    }
    return palabras;
}

static std::string unir(const std::vector<std::string>& textos) {
    std::string unido;
    for (const std::string& texto : textos) {
        if (!unido.empty()) {
            unido += ", ";
        }
        unido += texto;
    }
    if (unido.empty()) {
        return "-";
    }
    return unido;
}

static std::string siONo(bool valor) {
    if (valor) {
        return "sí";
    }
    return "no";
}

// Preguntas con respuesta en una seccion: ¿la encuentra la busqueda?
static void informarPreguntasConSeccion(const std::vector<PreguntaDeEvaluacion>& preguntas,
                                        const Recuperador& recuperador) {
    std::cout << "## Preguntas que citan una sección\n\n"
              << "| Pregunta | Posición de la sección citada | Datos entre los " << kFragmentosParaElModelo
              << " primeros | Términos desconocidos | Primer fragmento recuperado |\n"
              << "| :--- | ---: | :--- | :--- | :--- |\n";

    size_t preguntasMedidas = 0;
    int seccionEnPrimerLugar = 0;
    int seccionEntreTres = 0;
    int seccionEntreLosEnviados = 0;
    int datosEntreTres = 0;
    int datosEntreLosEnviados = 0;
    int conTerminosDesconocidos = 0;
    size_t totalDePalabras = 0;
    size_t maximoDePalabras = 0;

    for (const PreguntaDeEvaluacion& pregunta : preguntas) {
        if (pregunta.seccion.empty()) {
            continue;
        }
        ResultadoDeBusqueda resultado = recuperador.buscar(pregunta.pregunta, kFragmentosConsiderados);
        preguntasMedidas++;

        size_t posicion = posicionDeLaSeccionCitada(pregunta, resultado);
        std::string posicionTexto = "no aparece";
        if (posicion > 0) {
            posicionTexto = std::to_string(posicion);
        }
        if (posicion == 1) {
            seccionEnPrimerLugar++;
        }
        if (posicion >= 1 && posicion <= 3) {
            seccionEntreTres++;
        }
        if (posicion >= 1 && posicion <= kFragmentosParaElModelo) {
            seccionEntreLosEnviados++;
        }

        if (losPrimerosContienenLosDatos(pregunta, resultado, 3)) {
            datosEntreTres++;
        }
        bool datosEnLosEnviados = losPrimerosContienenLosDatos(pregunta, resultado, kFragmentosParaElModelo);
        if (datosEnLosEnviados) {
            datosEntreLosEnviados++;
        }
        if (!resultado.terminosDesconocidos.empty()) {
            conTerminosDesconocidos++;
        }

        size_t palabras = palabrasDeLosPrimeros(resultado, kFragmentosParaElModelo);
        totalDePalabras += palabras;
        if (palabras > maximoDePalabras) {
            maximoDePalabras = palabras;
        }

        std::string primerFragmento = "-";
        if (!resultado.fragmentos.empty()) {
            const Fragmento& primero = resultado.fragmentos[0].fragmento;
            primerFragmento = primero.documento + ": " + primero.titulo;
        }
        std::cout << "| " << pregunta.id << " " << pregunta.pregunta << " | " << posicionTexto << " | "
                  << siONo(datosEnLosEnviados) << " | " << unir(resultado.terminosDesconocidos) << " | "
                  << primerFragmento << " |\n";
    }

    size_t mediaDePalabras = 0;
    if (preguntasMedidas > 0) {
        mediaDePalabras = totalDePalabras / preguntasMedidas;
    }
    std::cout << "\nDe " << preguntasMedidas << " preguntas:\n\n"
              << "- Sección citada: " << seccionEnPrimerLugar << " en primer lugar, " << seccionEntreTres
              << " entre los 3 primeros, " << seccionEntreLosEnviados << " entre los " << kFragmentosParaElModelo
              << " primeros.\n"
              << "- Datos esperados presentes: " << datosEntreTres << " con los 3 primeros fragmentos, "
              << datosEntreLosEnviados << " con los " << kFragmentosParaElModelo << " primeros.\n"
              << "- Con algún término desconocido: " << conTerminosDesconocidos << ".\n"
              << "- Palabras de los " << kFragmentosParaElModelo << " primeros fragmentos: " << mediaDePalabras
              << " de media, " << maximoDePalabras << " como máximo.\n\n";
}

// Preguntas ambiguas, ajenas o sin cobertura: ¿que señales da la busqueda de que no hay respuesta?
// Las preguntas sobre una linea concreta no se listan: su respaldo es el traductor, no una seccion.
static void informarPreguntasSinSeccion(const std::vector<PreguntaDeEvaluacion>& preguntas,
                                        const Recuperador& recuperador) {
    std::cout << "## Preguntas sin sección citada\n\n"
              << "| Pregunta | Fragmentos recuperados | Mayor puntuación | Términos desconocidos |\n"
              << "| :--- | ---: | ---: | :--- |\n";

    for (const PreguntaDeEvaluacion& pregunta : preguntas) {
        if (!pregunta.seccion.empty() || !pregunta.programa.empty()) {
            continue;
        }
        ResultadoDeBusqueda resultado = recuperador.buscar(pregunta.pregunta, kFragmentosConsiderados);
        double mayorPuntuacion = 0;
        if (!resultado.fragmentos.empty()) {
            mayorPuntuacion = resultado.fragmentos[0].puntuacion;
        }
        std::cout << "| " << pregunta.id << " " << pregunta.pregunta << " | " << resultado.fragmentos.size()
                  << " | " << mayorPuntuacion << " | " << unir(resultado.terminosDesconocidos) << " |\n";
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Uso: medir_recuperacion <raiz_del_proyecto>\n";
        return 2;
    }
    try {
        std::filesystem::path raiz = argv[1];
        std::vector<Fragmento> base = cargarBaseDeConocimiento(raiz);
        Recuperador recuperador(base);
        std::vector<PreguntaDeEvaluacion> preguntas =
            leerPreguntasDeEvaluacion(raiz / "tests" / "asistente" / "preguntas_evaluacion.txt");

        std::cout << "# Medición de la búsqueda\n\n"
                  << "Base: " << base.size() << " fragmentos. La sección citada se busca entre los "
                  << kFragmentosConsiderados << " primeros de cada búsqueda.\n\n";
        informarPreguntasConSeccion(preguntas, recuperador);
        informarPreguntasSinSeccion(preguntas, recuperador);
    } catch (const std::exception& error) {
        std::cerr << "Error al medir la busqueda: " << error.what() << "\n";
        return 1;
    }
    return 0;
}
