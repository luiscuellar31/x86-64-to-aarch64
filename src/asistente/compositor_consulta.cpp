#include "compositor_consulta.hpp"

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

ConsultaPreparada prepararConsulta(const Recuperador& recuperador, const std::string& pregunta,
                                   const std::string& lineaSeleccionada) {
    std::string textoDeBusqueda = pregunta + "\n" + lineaSeleccionada;
    ResultadoDeBusqueda busqueda = recuperador.buscar(textoDeBusqueda, kFragmentosPorConsulta);

    ConsultaPreparada preparada;
    preparada.fragmentos = busqueda.fragmentos;
    preparada.hayMaterial = !busqueda.fragmentos.empty() || !lineaSeleccionada.empty();
    if (preparada.hayMaterial) {
        preparada.consulta = componerConsulta(pregunta, lineaSeleccionada, busqueda.fragmentos);
    }
    return preparada;
}
