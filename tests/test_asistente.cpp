#include <cassert>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "base_conocimiento.hpp"
#include "preguntas_evaluacion.hpp"
#include "texto.hpp"
#include "traductor.hpp"

static const std::filesystem::path kRaizDelProyecto = RAIZ_PROYECTO;

// Una letra, un digito, un guion bajo o un byte de un caracter acentuado forman parte de una palabra.
static bool esParteDePalabra(char caracter) {
    bool esByteDeCaracterAcentuado = static_cast<unsigned char>(caracter) >= 0x80;
    return esLetra(caracter) || esDigito(caracter) || caracter == '_' || esByteDeCaracterAcentuado;
}

// Busca el termino como palabra completa: "imul" no esta en "simula", ni "x0" en "x01".
// No distingue mayusculas de minusculas en las letras ASCII.
static bool contiene(const std::string& textoOriginal, const std::string& terminoOriginal) {
    std::string texto = aMinusculas(textoOriginal);
    std::string termino = aMinusculas(terminoOriginal);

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

void probarDivisionEnFragmentos() {
    std::cout << "[Test] Probando la division de un documento en fragmentos...\n";

    std::string markdown =
        "# Documento\n"
        "\n"
        "Presentacion.\n"
        "\n"
        "## 1. Primera\n"
        "\n"
        "### 1.1. Detalle\n"
        "Texto del detalle.\n"
        "```bash\n"
        "# Esto es un comentario de consola, no un encabezado\n"
        "cmake --build build\n"
        "```\n"
        "## 2. Segunda\n"
        "Texto de la segunda.\n"
        "#SinEspacio no es encabezado\n";

    std::vector<Fragmento> fragmentos = dividirEnFragmentos("docs/PRUEBA.md", markdown);
    // "1. Primera" solo agrupa una subseccion: no tiene contenido propio y no produce fragmento.
    assert(fragmentos.size() == 3);

    assert(fragmentos[0].documento == "docs/PRUEBA.md");
    assert(fragmentos[0].titulo == "Documento");
    assert(fragmentos[0].ruta == "Documento");
    assert(fragmentos[0].texto.find("Presentacion.") != std::string::npos);

    assert(fragmentos[1].titulo == "1.1. Detalle");
    assert(fragmentos[1].ruta == "Documento > 1. Primera > 1.1. Detalle");
    // La almohadilla dentro del bloque de codigo pertenece al texto del fragmento.
    assert(fragmentos[1].texto.find("# Esto es un comentario de consola") != std::string::npos);
    assert(fragmentos[1].texto.find("Segunda") == std::string::npos);

    assert(fragmentos[2].titulo == "2. Segunda");
    // Al volver a un nivel superior, la ruta deja atras las subsecciones anteriores.
    assert(fragmentos[2].ruta == "Documento > 2. Segunda");
    assert(fragmentos[2].texto.find("#SinEspacio no es encabezado") != std::string::npos);

    assert(dividirEnFragmentos("vacio.md", "").empty());
    assert(dividirEnFragmentos("sin_titulo.md", "Solo texto, sin encabezados.\n").empty());
}

void probarEnlacesDelIndice() {
    std::cout << "[Test] Probando la lectura de los documentos del indice...\n";

    std::string indice =
        "# Base\n"
        "Los requisitos estan en [OTRO.md](../OTRO.md), que no es parte de la base por estar en la prosa.\n"
        "| Documento | Que responde |\n"
        "| :--- | :--- |\n"
        "| [UNO.md](../UNO.md) | Algo. |\n"
        "| [DOS.md](DOS.md) | Otra cosa. |\n"
        "| Sin enlace | Nada. |\n";
    std::vector<std::string> documentos = documentosEnlazadosEnElIndice(indice);
    assert(documentos.size() == 2);
    assert(documentos[0] == "../UNO.md");
    assert(documentos[1] == "DOS.md");
}

void probarCargaDeLaBase() {
    std::cout << "[Test] Probando la carga de la base de conocimiento del proyecto...\n";

    std::vector<Fragmento> fragmentos = cargarBaseDeConocimiento(kRaizDelProyecto);
    assert(!fragmentos.empty());

    std::map<std::string, int> fragmentosPorDocumento;
    bool tieneLaReglaDeFlags = false;
    for (const Fragmento& fragmento : fragmentos) {
        fragmentosPorDocumento[fragmento.documento]++;
        assert(!fragmento.titulo.empty());
        assert(fragmento.texto.find_first_not_of(" \t\r\n") != std::string::npos);
        if (fragmento.documento == "docs/POLITICA_FLAGS.md" && fragmento.titulo == "4.2. Regla") {
            tieneLaReglaDeFlags = true;
            assert(fragmento.ruta == "Política de Tratamiento de Flags > 4. Control de dependencias de flags > 4.2. Regla");
        }
    }
    assert(tieneLaReglaDeFlags);

    // Los once documentos del indice, con sus rutas relativas a la raiz del proyecto.
    assert(fragmentosPorDocumento.size() == 11);
    for (const auto& documento : {"docs/SINTAXIS_ENTRADA.md", "docs/INSTRUCCIONES_SOPORTADAS.md",
                                  "docs/POLITICA_REGISTROS.md", "docs/POLITICA_FLAGS.md", "docs/ALCANCE_ABI.md",
                                  "docs/METRICAS.md", "ARCHITECTURE.md", "docs/ASISTENTE_DIDACTICO.md",
                                  "docs/conocimiento/REGLAS_TRADUCCION.md", "docs/conocimiento/DIAGNOSTICOS.md",
                                  "docs/conocimiento/EJEMPLOS.md"}) {
        assert(fragmentosPorDocumento.count(documento) == 1);
    }
    // Ni el README ni el propio indice forman parte de la base.
    assert(fragmentosPorDocumento.count("README.md") == 0);
    assert(fragmentosPorDocumento.count("docs/conocimiento/INDICE.md") == 0);

    // Cada regla de traduccion queda en su propio fragmento.
    assert(fragmentosPorDocumento["docs/conocimiento/REGLAS_TRADUCCION.md"] >= 28);
}

// ---------------------------------------------------------------------------------------
// Preguntas de evaluacion: cada respuesta esperada debe estar respaldada
// ---------------------------------------------------------------------------------------

static int preguntasConFallos = 0;

static void exigir(bool condicion, const PreguntaDeEvaluacion& pregunta, const std::string& motivo) {
    if (!condicion) {
        std::cout << "  FALLO en " << pregunta.id << ": " << motivo << "\n";
        preguntasConFallos++;
    }
}

// La seccion citada debe existir una sola vez y contener cada dato esperado.
static void comprobarRespaldoDocumental(const PreguntaDeEvaluacion& pregunta, const std::vector<Fragmento>& base) {
    const Fragmento* seccionCitada = nullptr;
    int coincidencias = 0;
    for (const Fragmento& fragmento : base) {
        if (fragmento.documento == pregunta.documento && fragmento.titulo == pregunta.seccion) {
            seccionCitada = &fragmento;
            coincidencias++;
        }
    }
    exigir(coincidencias == 1, pregunta,
           "la seccion '" + pregunta.seccion + "' de " + pregunta.documento + " aparece " +
           std::to_string(coincidencias) + " veces en la base");
    if (coincidencias != 1) {
        return;
    }

    exigir(!pregunta.datos.empty(), pregunta, "no indica ningun dato esperado");
    for (const std::string& dato : pregunta.datos) {
        exigir(contiene(seccionCitada->texto, dato), pregunta,
               "el dato '" + dato + "' no esta en la seccion citada");
    }
}

// Los datos esperados deben estar en lo que el traductor produce para la linea del programa.
static void comprobarRespaldoDelTraductor(const PreguntaDeEvaluacion& pregunta) {
    exigir(!pregunta.programa.empty() && pregunta.linea >= 1, pregunta, "no indica programa y linea");
    ResultadoTraduccion resultado = Traductor::traducir(pregunta.programa);

    std::string producidoPorElTraductor;
    const MapeoTraduccion* mapeo = resultado.buscarMapeoPorLineaX86(pregunta.linea);
    if (mapeo != nullptr) {
        producidoPorElTraductor = mapeo->codigoOrigen + "\n" + mapeo->codigoDestino + "\n" +
                                  mapeo->reglaId + "\n" + mapeo->explicacionCorta;
    }
    for (const Diagnostico& diagnostico : resultado.diagnosticos) {
        if (diagnostico.numeroLinea == pregunta.linea) {
            producidoPorElTraductor += "\n" + diagnostico.formatearConAyuda();
        }
    }

    exigir(!producidoPorElTraductor.empty(), pregunta, "el traductor no produce nada para esa linea");
    exigir(!pregunta.datos.empty(), pregunta, "no indica ningun dato esperado");
    for (const std::string& dato : pregunta.datos) {
        exigir(contiene(producidoPorElTraductor, dato), pregunta,
               "el dato '" + dato + "' no esta en lo que el traductor produce para la linea");
    }
}

// Una pregunta sin respuesta lo es porque sus terminos no aparecen en ningun documento.
static void comprobarAusenciaEnLaBase(const PreguntaDeEvaluacion& pregunta, const std::vector<Fragmento>& base) {
    exigir(!pregunta.ausentes.empty(), pregunta, "no indica que termino falta en la base");
    for (const std::string& ausente : pregunta.ausentes) {
        for (const Fragmento& fragmento : base) {
            bool aparece = contiene(fragmento.texto, ausente) || contiene(fragmento.titulo, ausente);
            exigir(!aparece, pregunta,
                   "el termino '" + ausente + "' si aparece en " + fragmento.documento + ", seccion '" +
                   fragmento.titulo + "'");
        }
    }
}

void probarPreguntasDeEvaluacion() {
    std::cout << "[Test] Probando que cada pregunta de evaluacion tenga respaldo...\n";

    std::vector<Fragmento> base = cargarBaseDeConocimiento(kRaizDelProyecto);
    std::vector<PreguntaDeEvaluacion> preguntas = leerPreguntasDeEvaluacion(
        kRaizDelProyecto / "tests" / "asistente" / "preguntas_evaluacion.txt");

    std::map<std::string, int> preguntasPorCategoria;
    std::map<std::string, int> vecesPorId;
    for (const PreguntaDeEvaluacion& pregunta : preguntas) {
        preguntasPorCategoria[pregunta.categoria]++;
        vecesPorId[pregunta.id]++;
        exigir(vecesPorId[pregunta.id] == 1, pregunta, "el identificador esta repetido");
        exigir(!pregunta.pregunta.empty(), pregunta, "no tiene texto de pregunta");
        // El identificador empieza por la letra de su categoria.
        exigir(pregunta.id.size() == 3 && pregunta.id.substr(0, 1) == pregunta.categoria, pregunta,
               "el identificador no corresponde a la categoria '" + pregunta.categoria + "'");

        bool tieneFuente = !pregunta.documento.empty() || !pregunta.seccion.empty();
        bool tienePrograma = !pregunta.programa.empty();

        if (pregunta.categoria == "A" || pregunta.categoria == "C") {
            exigir(pregunta.esperado == "responder", pregunta, "debe esperarse una respuesta");
            exigir(!tienePrograma, pregunta, "una pregunta documental no lleva programa");
            comprobarRespaldoDocumental(pregunta, base);
        } else if (pregunta.categoria == "B") {
            exigir(pregunta.esperado == "responder", pregunta, "debe esperarse una respuesta");
            exigir(!tieneFuente, pregunta, "su respaldo es el traductor, no una seccion");
            comprobarRespaldoDelTraductor(pregunta);
        } else if (pregunta.categoria == "D") {
            exigir(pregunta.esperado == "aclarar", pregunta, "debe esperarse una peticion de aclaracion");
            exigir(!tieneFuente && !tienePrograma && pregunta.datos.empty(), pregunta,
                   "una pregunta ambigua no lleva fuente, programa ni datos");
        } else if (pregunta.categoria == "E" || pregunta.categoria == "F") {
            exigir(pregunta.esperado == "declinar", pregunta, "debe esperarse que el asistente decline");
            exigir(!tieneFuente && !tienePrograma && pregunta.datos.empty(), pregunta,
                   "una pregunta sin respuesta no lleva fuente, programa ni datos");
            if (pregunta.categoria == "F") {
                comprobarAusenciaEnLaBase(pregunta, base);
            }
        } else {
            exigir(false, pregunta, "categoria desconocida '" + pregunta.categoria + "'");
        }
    }

    if (preguntasConFallos > 0) {
        std::cout << "  " << preguntasConFallos << " comprobaciones fallidas en las preguntas de evaluacion.\n";
    }
    assert(preguntasConFallos == 0);

    // El conjunto cubre las seis categorias con un minimo de preguntas cada una.
    assert(preguntas.size() >= 30 && preguntas.size() <= 50);
    assert(preguntasPorCategoria["A"] >= 10);
    assert(preguntasPorCategoria["B"] >= 8);
    assert(preguntasPorCategoria["C"] >= 8);
    assert(preguntasPorCategoria["D"] >= 4);
    assert(preguntasPorCategoria["E"] >= 4);
    assert(preguntasPorCategoria["F"] >= 4);

    std::cout << "  -> " << preguntas.size() << " preguntas con respaldo comprobado.\n";
}

int main() {
    std::cout << "=== Pruebas del asistente didactico: base de conocimiento y evaluacion ===\n";
    probarDivisionEnFragmentos();
    probarEnlacesDelIndice();
    probarCargaDeLaBase();
    probarPreguntasDeEvaluacion();
    std::cout << "Todas las pruebas del asistente pasaron con exito.\n";
    return 0;
}
