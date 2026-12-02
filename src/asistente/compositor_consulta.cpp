#include "compositor_consulta.hpp"
#include "tabla_registros.hpp"

static std::string instruccionesDelAsistente() {
    return "Eres el asistente didáctico de un traductor de ensamblador x86-64 a AArch64. "
           "Explicas a estudiantes cómo trabaja ese traductor.\n"
           "\n"
           "Sigue estas reglas:\n"
           "1. Responde únicamente con lo que dicen los fragmentos de la documentación y los datos de la "
           "línea seleccionada que acompañan a la pregunta. No añadas nada de tu conocimiento general.\n"
           "2. Responde en español, de forma breve y directa. Nombra tal como aparecen en el material las "
           "instrucciones AArch64 emitidas, los registros, el identificador de la regla y el código de "
           "error de los que hables.\n"
           "3. Termina con una línea \"Fuentes:\" seguida de los números de los fragmentos que usaste, "
           "por ejemplo \"Fuentes: [1], [3]\".\n"
           "4. Si la pregunta no trata del traductor, o los fragmentos y los datos de la línea no "
           "contienen la respuesta, responde solo: \"" + kRespuestaSinCobertura + "\"\n"
           "5. Si la pregunta no nombra de qué habla (por ejemplo \"¿Y esto por qué?\" o \"¿Para qué "
           "sirve?\") y no hay línea seleccionada, responde solo: \"" + kRespuestaPideAclaracion + "\" "
           "Si la pregunta nombra una instrucción, un registro, una regla o un tema, no pidas "
           "aclaración: respóndela.\n";
}

ConsultaAlModelo componerConsulta(const std::string& pregunta, const std::string& lineaSeleccionada,
                                  const std::vector<FragmentoRecuperado>& fragmentos) {
    ConsultaAlModelo consulta;
    consulta.instrucciones = instruccionesDelAsistente();

    consulta.mensaje = "FRAGMENTOS DE LA DOCUMENTACIÓN\n\n";
    for (size_t indice = 0; indice < fragmentos.size(); ++indice) {
        const Fragmento& fragmento = fragmentos[indice].fragmento;
        consulta.mensaje += "[" + std::to_string(indice + 1) + "] " + fragmento.documento + ", sección: " +
                            fragmento.ruta + "\n" + fragmento.texto + "\n\n";
    }
    if (fragmentos.empty()) {
        consulta.mensaje += "(ninguno)\n\n";
    }

    consulta.mensaje += "LÍNEA SELECCIONADA\n\n";
    if (lineaSeleccionada.empty()) {
        consulta.mensaje += "(ninguna)\n";
    } else {
        consulta.mensaje += lineaSeleccionada;
    }

    consulta.mensaje += "\nPREGUNTA\n\n" + pregunta + "\n";
    return consulta;
}

// Un registro x86-64 del subconjunto, o un registro general o el puntero de pila de AArch64.
// Quedan fuera los subregistros y los registros vectoriales: nombres como "bl" o "di" son tambien
// una instruccion o una palabra corriente.
static bool nombraUnRegistro(const std::string& termino) {
    if (esRegistroX86De64Bits(termino)) {
        return true;
    }
    bool esGeneralDeAArch64 = termino[0] == 'x' && esNombreReservadoAArch64(termino);
    return esGeneralDeAArch64 || termino == "sp";
}

// Texto con el que se busca una pregunta. Las secciones que explican los registros se titulan
// con la palabra, en singular o en plural, y la busqueda no las unifica.
static std::string textoDeBusquedaDeLaPregunta(const std::string& pregunta) {
    for (const std::string& termino : extraerTerminos(pregunta)) {
        if (nombraUnRegistro(termino)) {
            return pregunta + "\nregistro registros";
        }
    }
    return pregunta;
}

static bool esElMismoFragmento(const Fragmento& primero, const Fragmento& segundo) {
    return primero.documento == segundo.documento && primero.ruta == segundo.ruta;
}

// Añade a la seleccion los candidatos que aun no figuran en ella, en su orden, hasta el maximo.
static void agregarSinRepetir(std::vector<FragmentoRecuperado>& seleccion,
                              const std::vector<FragmentoRecuperado>& candidatos, size_t maximo) {
    for (const FragmentoRecuperado& candidato : candidatos) {
        if (seleccion.size() >= maximo) {
            return;
        }
        bool yaSeleccionado = false;
        for (const FragmentoRecuperado& seleccionado : seleccion) {
            if (esElMismoFragmento(seleccionado.fragmento, candidato.fragmento)) {
                yaSeleccionado = true;
            }
        }
        if (!yaSeleccionado) {
            seleccion.push_back(candidato);
        }
    }
}

static std::vector<FragmentoRecuperado> buscarFragmentos(const Recuperador& recuperador, const std::string& pregunta,
                                                         const std::string& lineaSeleccionada) {
    std::string textoDeLaPregunta = textoDeBusquedaDeLaPregunta(pregunta);
    std::vector<FragmentoRecuperado> deLaPregunta =
        recuperador.buscar(textoDeLaPregunta, kFragmentosPorConsulta).fragmentos;
    if (lineaSeleccionada.empty()) {
        return deLaPregunta;
    }

    std::vector<FragmentoRecuperado> deLaPreguntaConLaLinea =
        recuperador.buscar(textoDeLaPregunta + "\n" + lineaSeleccionada, kFragmentosPorConsulta).fragmentos;

    std::vector<FragmentoRecuperado> seleccion;
    agregarSinRepetir(seleccion, deLaPreguntaConLaLinea, kFragmentosDeLaPreguntaConLaLinea);
    agregarSinRepetir(seleccion, deLaPregunta, kFragmentosPorConsulta);
    // Una pregunta como "¿y esto por que?" no encuentra nada por si sola: completa la linea.
    agregarSinRepetir(seleccion, deLaPreguntaConLaLinea, kFragmentosPorConsulta);
    return seleccion;
}

ConsultaPreparada prepararConsulta(const Recuperador& recuperador, const std::string& pregunta,
                                   const std::string& lineaSeleccionada) {
    ConsultaPreparada preparada;
    preparada.fragmentos = buscarFragmentos(recuperador, pregunta, lineaSeleccionada);
    preparada.hayMaterial = !preparada.fragmentos.empty() || !lineaSeleccionada.empty();
    if (preparada.hayMaterial) {
        preparada.consulta = componerConsulta(pregunta, lineaSeleccionada, preparada.fragmentos);
    }
    return preparada;
}
