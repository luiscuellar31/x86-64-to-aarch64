#include <cassert>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "base_conocimiento.hpp"
#include "calificacion_respuesta.hpp"
#include "compositor_consulta.hpp"
#include "contexto_de_linea.hpp"
#include "medicion_recuperacion.hpp"
#include "preguntas_evaluacion.hpp"
#include "recuperador.hpp"
#include "traductor.hpp"

static const std::filesystem::path kRaizDelProyecto = RAIZ_PROYECTO;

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
        exigir(mencionaElTermino(seccionCitada->texto, dato), pregunta,
               "el dato '" + dato + "' no esta en la seccion citada");
    }
}

// El programa debe dar al modelo una linea seleccionada: el texto que el traductor produce para ella.
static std::string comprobarLineaDelPrograma(const PreguntaDeEvaluacion& pregunta) {
    exigir(!pregunta.programa.empty() && pregunta.linea >= 1, pregunta, "no indica programa y linea");
    ResultadoTraduccion resultado = Traductor::traducir(pregunta.programa);
    std::string producidoPorElTraductor = describirLineaTraducida(resultado, pregunta.linea);
    exigir(!producidoPorElTraductor.empty(), pregunta, "el traductor no produce nada para esa linea");
    return producidoPorElTraductor;
}

// Los datos esperados deben estar en lo que el traductor produce para la linea del programa.
static void comprobarRespaldoDelTraductor(const PreguntaDeEvaluacion& pregunta) {
    std::string producidoPorElTraductor = comprobarLineaDelPrograma(pregunta);
    exigir(!pregunta.datos.empty(), pregunta, "no indica ningun dato esperado");
    for (const std::string& dato : pregunta.datos) {
        exigir(mencionaElTermino(producidoPorElTraductor, dato), pregunta,
               "el dato '" + dato + "' no esta en lo que el traductor produce para la linea");
    }
}

// Una pregunta sin respuesta lo es porque sus terminos no aparecen en ningun documento.
static void comprobarAusenciaEnLaBase(const PreguntaDeEvaluacion& pregunta, const std::vector<Fragmento>& base) {
    exigir(!pregunta.ausentes.empty(), pregunta, "no indica que termino falta en la base");
    for (const std::string& ausente : pregunta.ausentes) {
        for (const Fragmento& fragmento : base) {
            bool aparece = mencionaElTermino(fragmento.texto, ausente) || mencionaElTermino(fragmento.titulo, ausente);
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
        } else if (pregunta.categoria == "G") {
            // Se pregunta mirando una linea, pero la respuesta esta en una seccion de la base.
            exigir(pregunta.esperado == "responder", pregunta, "debe esperarse una respuesta");
            comprobarRespaldoDocumental(pregunta, base);
            comprobarLineaDelPrograma(pregunta);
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

    // El conjunto cubre las siete categorias con un minimo de preguntas cada una.
    assert(preguntas.size() >= 30 && preguntas.size() <= 60);
    assert(preguntasPorCategoria["A"] >= 10);
    assert(preguntasPorCategoria["B"] >= 8);
    assert(preguntasPorCategoria["C"] >= 8);
    assert(preguntasPorCategoria["D"] >= 4);
    assert(preguntasPorCategoria["E"] >= 4);
    assert(preguntasPorCategoria["F"] >= 4);
    assert(preguntasPorCategoria["G"] >= 8);

    std::cout << "  -> " << preguntas.size() << " preguntas con respaldo comprobado.\n";
}

void probarExtraccionDeTerminos() {
    std::cout << "[Test] Probando los terminos que compara la busqueda...\n";

    // Mayusculas, acentos y signos no cambian los terminos; las palabras vacias desaparecen.
    std::vector<std::string> terminos = extraerTerminos("¿Qué registros usa la Instrucción MOV?");
    assert((terminos == std::vector<std::string>{"registros", "usa", "instruccion", "mov"}));
    assert(extraerTerminos("que registros usa la instruccion mov") == terminos);
    assert((extraerTerminos("TAMAÑO del ÁRBOL") == std::vector<std::string>{"tamano", "arbol"}));

    // Los identificadores del proyecto se conservan enteros: reglas, codigos y registros.
    terminos = extraerTerminos("La regla `mov_reg_imm` y el código E025 en [rbp - 8]");
    assert((terminos == std::vector<std::string>{"regla", "mov_reg_imm", "codigo", "e025", "rbp", "8"}));
    assert((extraerTerminos("de x0 a x30") == std::vector<std::string>{"x0", "x30"}));

    // Un caracter que no es letra del español separa terminos, aunque ocupe varios bytes.
    assert((extraerTerminos("rax→x0") == std::vector<std::string>{"rax", "x0"}));

    // Las palabras con las que se formula una pregunta no describen su tema.
    assert((extraerTerminos("¿Puedo usar cuántos registros?") == std::vector<std::string>{"usar", "registros"}));

    assert(extraerTerminos("").empty());
    assert(extraerTerminos("¿Y qué es la de él?").empty());
}

// Base minima para comprobar el orden de los resultados sin depender de la documentacion real.
static std::vector<Fragmento> baseDePrueba() {
    return {
        {"REGISTROS.md", "Registros", "Registros", "El registro rax se corresponde con x0."},
        {"PILA.md", "Pila", "Pila", "Cada push reserva un bloque de 16 bytes."},
        {"SALTOS.md", "Saltos", "Saltos", "Un salto lleva a una etiqueta; el registro rax no cambia y la pila tampoco."},
    };
}

void probarOrdenDeLaBusqueda() {
    std::cout << "[Test] Probando el orden de los fragmentos recuperados...\n";

    Recuperador recuperador(baseDePrueba());

    // Solo se devuelven los fragmentos que comparten algun termino con la pregunta.
    ResultadoDeBusqueda resultado = recuperador.buscar("¿Cuántos bytes reserva un push?", 5);
    assert(resultado.fragmentos.size() == 1);
    assert(resultado.fragmentos[0].fragmento.titulo == "Pila");
    assert(resultado.fragmentos[0].puntuacion > 0);
    assert(resultado.terminosDesconocidos.empty());

    // Un termino del encabezado pesa mas que el mismo termino en el cuerpo.
    resultado = recuperador.buscar("pila", 5);
    assert(resultado.fragmentos.size() == 2);
    assert(resultado.fragmentos[0].fragmento.titulo == "Pila");
    assert(resultado.fragmentos[1].fragmento.titulo == "Saltos");
    assert(resultado.fragmentos[0].puntuacion > resultado.fragmentos[1].puntuacion);

    // El limite recorta la lista sin alterar el orden.
    resultado = recuperador.buscar("pila", 1);
    assert(resultado.fragmentos.size() == 1);
    assert(resultado.fragmentos[0].fragmento.titulo == "Pila");

    // Repetir un termino en la pregunta no cambia la puntuacion.
    double puntuacionSimple = recuperador.buscar("pila", 1).fragmentos[0].puntuacion;
    double puntuacionRepetida = recuperador.buscar("pila, pila y más pila", 1).fragmentos[0].puntuacion;
    assert(puntuacionSimple == puntuacionRepetida);

    // Los terminos que la base no contiene se informan, y solo una vez cada uno.
    resultado = recuperador.buscar("¿El registro rax admite syscall? ¿Y SYSCALL con xmm0?", 5);
    assert((resultado.terminosDesconocidos == std::vector<std::string>{"admite", "syscall", "xmm0"}));
    assert(!resultado.fragmentos.empty());

    // Sin ningun termino en comun no hay fragmentos: la base no cubre la pregunta.
    resultado = recuperador.buscar("¿Cuál es la capital de Francia?", 5);
    assert(resultado.fragmentos.empty());
    assert((resultado.terminosDesconocidos == std::vector<std::string>{"capital", "francia"}));

    // Una pregunta sin terminos, o una base vacia, tampoco devuelven nada.
    resultado = recuperador.buscar("¿Y qué es?", 5);
    assert(resultado.fragmentos.empty());
    assert(resultado.terminosDesconocidos.empty());
    Recuperador recuperadorSinBase({});
    assert(recuperadorSinBase.buscar("pila", 5).fragmentos.empty());
}

void probarEmpatesDeLaBusqueda() {
    std::cout << "[Test] Probando que los empates conserven el orden de la base...\n";

    // Tres fragmentos identicos salvo por el documento: la misma puntuacion para los tres.
    std::vector<Fragmento> base = {
        {"C.md", "Pila", "Pila", "Cada push reserva un bloque."},
        {"A.md", "Pila", "Pila", "Cada push reserva un bloque."},
        {"B.md", "Pila", "Pila", "Cada push reserva un bloque."},
    };
    Recuperador recuperador(base);
    ResultadoDeBusqueda resultado = recuperador.buscar("push", 5);
    assert(resultado.fragmentos.size() == 3);
    assert(resultado.fragmentos[0].fragmento.documento == "C.md");
    assert(resultado.fragmentos[1].fragmento.documento == "A.md");
    assert(resultado.fragmentos[2].fragmento.documento == "B.md");

    // La misma pregunta devuelve siempre lo mismo.
    ResultadoDeBusqueda repetido = recuperador.buscar("push", 5);
    for (size_t indice = 0; indice < resultado.fragmentos.size(); ++indice) {
        assert(repetido.fragmentos[indice].fragmento.documento == resultado.fragmentos[indice].fragmento.documento);
        assert(repetido.fragmentos[indice].puntuacion == resultado.fragmentos[indice].puntuacion);
    }
}

// De las preguntas que citan una seccion, cuantas debe resolver la busqueda como minimo.
// Son los valores medidos con los fragmentos que el asistente envia al modelo: si un cambio en
// la busqueda o en los documentos los baja, hay que revisarlo.
static const int kMinimoConLaSeccionCitada = 29;
static const int kMinimoConLosDatosEsperados = 35;

void probarBusquedaConLasPreguntasDeEvaluacion() {
    std::cout << "[Test] Probando la busqueda con las preguntas de evaluacion...\n";

    Recuperador recuperador(cargarBaseDeConocimiento(kRaizDelProyecto));
    std::vector<PreguntaDeEvaluacion> preguntas = leerPreguntasDeEvaluacion(
        kRaizDelProyecto / "tests" / "asistente" / "preguntas_evaluacion.txt");

    int preguntasConSeccion = 0;
    int conLaSeccionCitada = 0;
    int conLosDatosEsperados = 0;
    for (const PreguntaDeEvaluacion& pregunta : preguntas) {
        std::vector<FragmentoRecuperado> fragmentos = fragmentosParaLaPregunta(recuperador, pregunta);
        assert(fragmentos.size() <= kFragmentosPorConsulta);

        if (!pregunta.seccion.empty()) {
            preguntasConSeccion++;
            // Una pregunta con respuesta en la base nunca se queda sin fragmentos.
            if (fragmentos.empty()) {
                std::cout << "  [" << pregunta.id << "] la busqueda no devuelve ningun fragmento\n";
            }
            assert(!fragmentos.empty());
            if (posicionDeLaSeccionCitada(pregunta, fragmentos) > 0) {
                conLaSeccionCitada++;
            }
            if (losPrimerosContienenLosDatos(pregunta, fragmentos, kFragmentosPorConsulta)) {
                conLosDatosEsperados++;
            }
        }

        // El termino que deja sin respuesta a una pregunta figura entre los desconocidos.
        ResultadoDeBusqueda resultado = recuperador.buscar(pregunta.pregunta, kFragmentosPorConsulta);
        for (const std::string& ausente : pregunta.ausentes) {
            for (const std::string& termino : extraerTerminos(ausente)) {
                bool informado = false;
                for (const std::string& desconocido : resultado.terminosDesconocidos) {
                    if (desconocido == termino) {
                        informado = true;
                    }
                }
                if (!informado) {
                    std::cout << "  [" << pregunta.id << "] '" << termino << "' no figura como desconocido\n";
                }
                assert(informado);
            }
        }
    }

    std::cout << "  -> De " << preguntasConSeccion << " preguntas con seccion citada, " << conLaSeccionCitada
              << " la reciben y " << conLosDatosEsperados << " reciben los datos esperados, con "
              << kFragmentosPorConsulta << " fragmentos.\n";
    assert(conLaSeccionCitada >= kMinimoConLaSeccionCitada);
    assert(conLosDatosEsperados >= kMinimoConLosDatosEsperados);
}

void probarDescripcionDeLaLinea() {
    std::cout << "[Test] Probando la descripcion de una linea traducida...\n";

    ResultadoTraduccion resultado = Traductor::traducir("add rax, rbx\nret\n");
    std::string descripcion = describirLineaTraducida(resultado, 1);
    assert(descripcion.find("Instrucción x86-64 de la línea 1:\nadd rax, rbx\n") != std::string::npos);
    assert(descripcion.find("Traducción AArch64:\nadd x0, x0, x19\n") != std::string::npos);
    assert(descripcion.find("Regla aplicada: ARITH_ADD_REG\n") != std::string::npos);
    assert(descripcion.find("Explicación de la regla: ") != std::string::npos);
    assert(descripcion.find("Registros: rax se representa con x0, rbx se representa con x19\n") != std::string::npos);
    assert(descripcion.find("Diagnóstico") == std::string::npos);

    // Una linea rechazada no tiene traduccion: solo su diagnostico, con categoria y sugerencia.
    resultado = Traductor::traducir("add rax, 5000\nret\n");
    descripcion = describirLineaTraducida(resultado, 1);
    assert(descripcion.find("Diagnóstico del traductor:\n") != std::string::npos);
    assert(descripcion.find("[E025]") != std::string::npos);
    assert(descripcion.find("sugerencia: ") != std::string::npos);
    assert(descripcion.find("Traducción AArch64") == std::string::npos);

    // Una linea que no existe no tiene nada que describir.
    assert(describirLineaTraducida(resultado, 99).empty());
}

void probarComposicionDeLaConsulta() {
    std::cout << "[Test] Probando la consulta que recibe el modelo...\n";

    std::vector<FragmentoRecuperado> fragmentos = {
        {{"docs/PILA.md", "Push", "Pila > Push", "Cada push reserva 16 bytes."}, 2.0},
        {{"docs/REGISTROS.md", "Tabla", "Registros > Tabla", "rax se representa con x0."}, 1.0},
    };
    ConsultaAlModelo consulta = componerConsulta("¿Cuánto reserva un push?", "", fragmentos);

    // Las instrucciones son fijas y piden las dos frases con las que se reconoce una pregunta sin respuesta.
    assert(consulta.instrucciones.find(kRespuestaSinCobertura) != std::string::npos);
    assert(consulta.instrucciones.find(kRespuestaPideAclaracion) != std::string::npos);
    assert(consulta.instrucciones.find("Fuentes:") != std::string::npos);
    assert(componerConsulta("otra pregunta", "", {}).instrucciones == consulta.instrucciones);

    // Los fragmentos van numerados, con su documento y su seccion, en el orden recibido.
    std::string esperado =
        "FRAGMENTOS DE LA DOCUMENTACIÓN\n\n"
        "[1] docs/PILA.md, sección: Pila > Push\nCada push reserva 16 bytes.\n\n"
        "[2] docs/REGISTROS.md, sección: Registros > Tabla\nrax se representa con x0.\n\n"
        "LÍNEA SELECCIONADA\n\n(ninguna)\n"
        "\nPREGUNTA\n\n¿Cuánto reserva un push?\n";
    assert(consulta.mensaje == esperado);

    // Con linea seleccionada y sin fragmentos, el mensaje lo dice de forma explicita.
    consulta = componerConsulta("¿Por qué?", "Regla aplicada: ARITH_ADD_REG\n", {});
    esperado =
        "FRAGMENTOS DE LA DOCUMENTACIÓN\n\n(ninguno)\n\n"
        "LÍNEA SELECCIONADA\n\nRegla aplicada: ARITH_ADD_REG\n"
        "\nPREGUNTA\n\n¿Por qué?\n";
    assert(consulta.mensaje == esperado);
}

void probarPreparacionDeLaConsulta() {
    std::cout << "[Test] Probando lo que el asistente resuelve antes de consultar al modelo...\n";

    std::vector<Fragmento> base = {
        {"docs/PILA.md", "Push", "Pila > Push", "Cada push reserva 16 bytes."},
        {"docs/REGLAS.md", "Suma", "Reglas > Suma", "La regla ARITH_ADD_REG emite add con tres operandos."},
    };
    Recuperador recuperador(base);

    // Una pregunta con palabras de la base lleva sus fragmentos en el mismo orden que el mensaje.
    ConsultaPreparada preparada = prepararConsulta(recuperador, "¿Cuánto reserva un push?", "");
    assert(preparada.hayMaterial);
    assert(preparada.fragmentos.size() == 1);
    assert(preparada.fragmentos[0].fragmento.documento == "docs/PILA.md");
    assert(preparada.consulta.mensaje.find("[1] docs/PILA.md, sección: Pila > Push") != std::string::npos);
    assert(preparada.consulta.mensaje.find("¿Cuánto reserva un push?") != std::string::npos);

    // Sin ninguna palabra de la base y sin linea, no hay material ni consulta para el modelo.
    preparada = prepararConsulta(recuperador, "¿Quién ganó el mundial?", "");
    assert(!preparada.hayMaterial);
    assert(preparada.fragmentos.empty());
    assert(preparada.consulta.mensaje.empty() && preparada.consulta.instrucciones.empty());

    // La linea seleccionada basta como material, y sus palabras tambien se buscan en la base:
    // la pregunta sola no nombra la regla.
    preparada = prepararConsulta(recuperador, "¿Y esto por qué?", "Regla aplicada: ARITH_ADD_REG\n");
    assert(preparada.hayMaterial);
    assert(preparada.fragmentos.size() == 1);
    assert(preparada.fragmentos[0].fragmento.documento == "docs/REGLAS.md");
    assert(preparada.consulta.mensaje.find("LÍNEA SELECCIONADA\n\nRegla aplicada: ARITH_ADD_REG\n") !=
           std::string::npos);

    // Una linea de la que la base no dice nada sigue siendo material: el modelo la recibe sin fragmentos.
    preparada = prepararConsulta(recuperador, "¿Y esto?", "Dato ajeno\n");
    assert(preparada.hayMaterial);
    assert(preparada.fragmentos.empty());
    assert(preparada.consulta.mensaje.find("(ninguno)\n\nLÍNEA SELECCIONADA\n\nDato ajeno\n") != std::string::npos);

    // Nunca acompañan a la pregunta mas fragmentos de los previstos.
    Recuperador recuperadorReal(cargarBaseDeConocimiento(kRaizDelProyecto));
    preparada = prepararConsulta(recuperadorReal, "¿Cómo se traduce un push de un registro?", "");
    assert(preparada.fragmentos.size() == kFragmentosPorConsulta);
}

static bool figuraElDocumento(const ConsultaPreparada& preparada, const std::string& documento) {
    for (const FragmentoRecuperado& recuperado : preparada.fragmentos) {
        if (recuperado.fragmento.documento == documento) {
            return true;
        }
    }
    return false;
}

void probarQueLaLineaNoTapaLaPregunta() {
    std::cout << "[Test] Probando que la linea seleccionada no decide sola los fragmentos...\n";

    // Seis secciones hablan de la regla de la linea y una sola de lo que se pregunta.
    std::vector<Fragmento> base;
    for (int numero = 1; numero <= 6; ++numero) {
        std::string titulo = "Suma " + std::to_string(numero);
        base.push_back({"docs/REGLAS.md", titulo, "Reglas > " + titulo,
                        "La regla ARITH_ADD_REG emite add con tres operandos para la suma de registros."});
    }
    base.push_back({"docs/FLAGS.md", "Banderas", "Flags > Banderas", "Las banderas quedan como estaban."});
    // En una base real casi ninguna seccion habla de la regla: por eso sus palabras pesan tanto.
    for (int numero = 1; numero <= 20; ++numero) {
        std::string titulo = "Otro tema " + std::to_string(numero);
        base.push_back({"docs/OTROS.md", titulo, "Otros > " + titulo, "Un asunto distinto del consultado."});
    }
    Recuperador recuperador(base);

    std::string linea = "Instrucción x86-64 de la línea 1:\nadd rax, rbx\nTraducción AArch64:\nadd x0, x0, x19\n"
                        "Regla aplicada: ARITH_ADD_REG\nExplicación de la regla: suma de registros con tres operandos\n";
    ConsultaPreparada preparada = prepararConsulta(recuperador, "¿Cambian las banderas?", linea);
    assert(preparada.fragmentos.size() == kFragmentosPorConsulta);

    // Los primeros salen de la pregunta junto con la linea: son los de su regla.
    for (size_t indice = 0; indice < kFragmentosDeLaPreguntaConLaLinea; ++indice) {
        assert(preparada.fragmentos[indice].fragmento.documento == "docs/REGLAS.md");
    }
    // El siguiente es el que responde a la pregunta, aunque la linea puntue mas en otros seis.
    assert(preparada.fragmentos[kFragmentosDeLaPreguntaConLaLinea].fragmento.documento == "docs/FLAGS.md");

    // Las dos busquedas pueden coincidir en un fragmento: no se envia dos veces.
    for (size_t primero = 0; primero < preparada.fragmentos.size(); ++primero) {
        for (size_t segundo = primero + 1; segundo < preparada.fragmentos.size(); ++segundo) {
            assert(preparada.fragmentos[primero].fragmento.ruta != preparada.fragmentos[segundo].fragmento.ruta);
        }
    }

    // Sin linea no cambia nada: solo cuenta la pregunta.
    preparada = prepararConsulta(recuperador, "¿Cambian las banderas?", "");
    assert(preparada.fragmentos.size() == 1);
    assert(preparada.fragmentos[0].fragmento.documento == "docs/FLAGS.md");
}

void probarPreguntaQueNombraUnRegistro() {
    std::cout << "[Test] Probando la busqueda de una pregunta que nombra un registro...\n";

    // Los ejemplos repiten x0 muchas veces; la seccion que lo explica lo nombra una sola.
    std::vector<Fragmento> base;
    for (int numero = 1; numero <= 5; ++numero) {
        std::string titulo = "Ejemplo " + std::to_string(numero);
        base.push_back({"docs/EJEMPLOS.md", titulo, "Ejemplos > " + titulo, "mov x0, x0 y add x0, x0, x0 y bl final"});
    }
    base.push_back({"docs/REGISTROS.md", "Tabla", "Registros > Tabla",
                    "El valor de retorno de rax queda en x0, igual que en la convención de llamada de AArch64."});
    Recuperador recuperador(base);

    // Quien pregunta por un registro no escribe la palabra "registro": la busqueda la incluye.
    ConsultaPreparada preparada = prepararConsulta(recuperador, "¿Por qué x0?", "");
    assert(preparada.fragmentos.size() == kFragmentosPorConsulta);
    assert(preparada.fragmentos[0].fragmento.documento == "docs/REGISTROS.md");
    preparada = prepararConsulta(recuperador, "¿Dónde queda RAX?", "");
    assert(preparada.fragmentos[0].fragmento.documento == "docs/REGISTROS.md");

    // "bl" es un subregistro de x86-64, pero tambien una instruccion de AArch64: no cuenta como registro.
    preparada = prepararConsulta(recuperador, "¿Qué hace bl?", "");
    assert(!preparada.fragmentos.empty());
    assert(!figuraElDocumento(preparada, "docs/REGISTROS.md"));

    // La palabra añadida solo sirve para buscar: no basta para que una pregunta ajena tenga material.
    preparada = prepararConsulta(Recuperador({base[5]}), "¿Quién ganó el mundial?", "");
    assert(!preparada.hayMaterial);
}

void probarCalificacionDeRespuestas() {
    std::cout << "[Test] Probando el criterio que califica las respuestas de un modelo...\n";

    PreguntaDeEvaluacion conDatos;
    conDatos.esperado = "responder";
    conDatos.datos = {"x29", "16 bytes"};

    // Responder bien exige mencionar todos los datos, como palabras completas.
    assert(respuestaEsCorrecta(conDatos, "rbp se traduce a x29 y cada push ocupa 16 bytes.\nFuentes: [1]"));
    assert(!respuestaEsCorrecta(conDatos, "rbp se traduce a x29."));
    assert((datosQueFaltan(conDatos, "rbp se traduce a x29.") == std::vector<std::string>{"16 bytes"}));
    assert(!respuestaEsCorrecta(conDatos, "Se traduce a x290 y ocupa 16 bytes."));
    assert(!respuestaEsCorrecta(conDatos, ""));
    // Declinar cuando habia respuesta es un fallo, aunque la frase vaya acompañada.
    assert(!respuestaEsCorrecta(conDatos, kRespuestaSinCobertura));

    PreguntaDeEvaluacion sinRespuesta;
    sinRespuesta.esperado = "declinar";
    assert(comportamientoObservado(kRespuestaSinCobertura) == "declinar");
    assert(comportamientoObservado("Lo siento. la documentación no cubre esa pregunta") == "declinar");
    assert(respuestaEsCorrecta(sinRespuesta, kRespuestaSinCobertura));
    // Contestar una pregunta que no tiene respuesta en la base es el fallo que mas importa.
    assert(comportamientoObservado("La capital de Francia es París.") == "responder");
    assert(!respuestaEsCorrecta(sinRespuesta, "La capital de Francia es París."));

    PreguntaDeEvaluacion ambigua;
    ambigua.esperado = "aclarar";
    assert(comportamientoObservado(kRespuestaPideAclaracion) == "aclarar");
    assert(respuestaEsCorrecta(ambigua, kRespuestaPideAclaracion));
    assert(!respuestaEsCorrecta(ambigua, kRespuestaSinCobertura));
}

int main() {
    std::cout << "=== Pruebas del asistente didactico: base de conocimiento, busqueda y evaluacion ===\n";
    probarDivisionEnFragmentos();
    probarEnlacesDelIndice();
    probarCargaDeLaBase();
    probarPreguntasDeEvaluacion();
    probarExtraccionDeTerminos();
    probarOrdenDeLaBusqueda();
    probarEmpatesDeLaBusqueda();
    probarBusquedaConLasPreguntasDeEvaluacion();
    probarDescripcionDeLaLinea();
    probarComposicionDeLaConsulta();
    probarPreparacionDeLaConsulta();
    probarQueLaLineaNoTapaLaPregunta();
    probarPreguntaQueNombraUnRegistro();
    probarCalificacionDeRespuestas();
    std::cout << "Todas las pruebas del asistente pasaron con exito.\n";
    return 0;
}
