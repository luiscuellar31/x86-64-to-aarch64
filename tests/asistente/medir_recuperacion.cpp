#include "base_conocimiento.hpp"
#include "compositor_consulta.hpp"
#include "medicion_recuperacion.hpp"
#include "preguntas_evaluacion.hpp"
#include "recuperador.hpp"
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

// Mide la busqueda con las preguntas de evaluacion y escribe un informe en Markdown:
// una fila por pregunta y un resumen. No usa ningun modelo.

// Cuantos fragmentos se piden al mostrar que encuentra la busqueda para una pregunta sin respuesta.
static const size_t kFragmentosConsiderados = 10;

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

// Tamaño del material que acompaña a la pregunta.
static size_t palabrasDeLosFragmentos(const std::vector<FragmentoRecuperado>& fragmentos) {
    size_t palabras = 0;
    for (const FragmentoRecuperado& recuperado : fragmentos) {
        palabras += contarPalabras(recuperado.fragmento.texto);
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

// Preguntas con respuesta en una seccion: ¿figura entre los fragmentos que recibe el modelo?
// Se informan por separado las que se hacen con una linea seleccionada y las que no.
static void informarPreguntasConSeccion(const std::vector<PreguntaDeEvaluacion>& preguntas,
                                        const Recuperador& recuperador, bool conLineaSeleccionada) {
    if (conLineaSeleccionada) {
        std::cout << "## Preguntas que citan una sección, con una línea seleccionada\n\n";
    } else {
        std::cout << "## Preguntas que citan una sección, sin línea seleccionada\n\n";
    }
    std::cout << "| Pregunta | Posición de la sección citada | Datos en los fragmentos enviados "
              << "| Términos desconocidos | Primer fragmento enviado |\n"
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
        bool tieneLinea = !pregunta.programa.empty();
        if (pregunta.seccion.empty() || tieneLinea != conLineaSeleccionada) {
            continue;
        }
        std::vector<FragmentoRecuperado> fragmentos = fragmentosParaLaPregunta(recuperador, pregunta);
        std::vector<std::string> terminosDesconocidos =
            recuperador.buscar(pregunta.pregunta, kFragmentosPorConsulta).terminosDesconocidos;
        preguntasMedidas++;

        size_t posicion = posicionDeLaSeccionCitada(pregunta, fragmentos);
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
        if (posicion >= 1 && posicion <= kFragmentosPorConsulta) {
            seccionEntreLosEnviados++;
        }

        if (losPrimerosContienenLosDatos(pregunta, fragmentos, 3)) {
            datosEntreTres++;
        }
        bool datosEnLosEnviados = losPrimerosContienenLosDatos(pregunta, fragmentos, kFragmentosPorConsulta);
        if (datosEnLosEnviados) {
            datosEntreLosEnviados++;
        }
        if (!terminosDesconocidos.empty()) {
            conTerminosDesconocidos++;
        }

        size_t palabras = palabrasDeLosFragmentos(fragmentos);
        totalDePalabras += palabras;
        if (palabras > maximoDePalabras) {
            maximoDePalabras = palabras;
        }

        std::string primerFragmento = "-";
        if (!fragmentos.empty()) {
            const Fragmento& primero = fragmentos[0].fragmento;
            primerFragmento = primero.documento + ": " + primero.titulo;
        }
        std::cout << "| " << pregunta.id << " " << pregunta.pregunta << " | " << posicionTexto << " | "
                  << siONo(datosEnLosEnviados) << " | " << unir(terminosDesconocidos) << " | "
                  << primerFragmento << " |\n";
    }

    size_t mediaDePalabras = 0;
    if (preguntasMedidas > 0) {
        mediaDePalabras = totalDePalabras / preguntasMedidas;
    }
    std::cout << "\nDe " << preguntasMedidas << " preguntas:\n\n"
              << "- Sección citada: " << seccionEnPrimerLugar << " en primer lugar, " << seccionEntreTres
              << " entre los 3 primeros, " << seccionEntreLosEnviados << " entre los " << kFragmentosPorConsulta
              << " primeros.\n"
              << "- Datos esperados presentes: " << datosEntreTres << " con los 3 primeros fragmentos, "
              << datosEntreLosEnviados << " con los " << kFragmentosPorConsulta << " primeros.\n"
              << "- Con algún término desconocido: " << conTerminosDesconocidos << ".\n"
              << "- Palabras de los fragmentos enviados: " << mediaDePalabras << " de media, "
              << maximoDePalabras << " como máximo.\n\n";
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
                  << kFragmentosPorConsulta << " fragmentos que el asistente envía al modelo con cada pregunta.\n\n";
        informarPreguntasConSeccion(preguntas, recuperador, false);
        informarPreguntasConSeccion(preguntas, recuperador, true);
        informarPreguntasSinSeccion(preguntas, recuperador);
    } catch (const std::exception& error) {
        std::cerr << "Error al medir la busqueda: " << error.what() << "\n";
        return 1;
    }
    return 0;
}
