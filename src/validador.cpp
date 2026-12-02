#include "validador.hpp"
#include "analisis_flags.hpp"
#include "analisis_pila.hpp"
#include "codificacion_aarch64.hpp"
#include "instrucciones_excluidas.hpp"
#include "tabla_registros.hpp"
#include <algorithm>
#include <cstdint>
#include <unordered_set>

static bool validarRegistro64(const std::string& nombreRegistro, const std::string& descripcionRegistro,
                              int numeroLinea, GestorDiagnosticos& gestor) {
    if (esSubregistroX86(nombreRegistro)) {
        gestor.agregarError(CodigosDiagnostico::kRegistroNoSoportado64Bit, numeroLinea,
                            "registro '" + nombreRegistro + "' no soportado en modo solo 64 bits");
        return false;
    }
    if (!esRegistroX86De64Bits(nombreRegistro)) {
        gestor.agregarError(CodigosDiagnostico::kRegistroNoSoportado64Bit, numeroLinea,
                            descripcionRegistro + " '" + nombreRegistro + "' no pertenece al subconjunto soportado de 64 bits");
        return false;
    }
    return true;
}

static bool esRegistroRsp(const Operando& operando) {
    return operando.esRegistro() && normalizarNombreRegistro(operando.valor) == "rsp";
}

static bool validarMemoriaLocal(const OperandoMemoria& memoria, int numeroLinea, GestorDiagnosticos& gestor) {
    if (esSubregistroX86(memoria.registroBase)) {
        gestor.agregarError(CodigosDiagnostico::kRegistroNoSoportado64Bit, numeroLinea,
                            "registro base '" + memoria.registroBase + "' no soportado en modo solo 64 bits");
        return false;
    }
    if (!validarRegistro64(memoria.registroBase, "el registro base", numeroLinea, gestor)) {
        return false;
    }
    std::string registroBase = normalizarNombreRegistro(memoria.registroBase);
    if (registroBase != "rbp" && registroBase != "rsp") {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "la memoria local solo admite rbp o rsp como registro base");
        return false;
    }
    if (memoria.anchoBits != 64) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "los accesos a memoria local solo admiten un ancho de 64 bits");
        return false;
    }
    if (!esDesplazamientoDeMemoria(memoria.desplazamiento)) {
        gestor.agregarError(CodigosDiagnostico::kOperandoNoCodificable, numeroLinea,
                            "el desplazamiento " + std::to_string(memoria.desplazamiento) +
                            " no cabe en ldr/str de AArch64: debe estar entre -256 y 255, "
                            "o ser un multiplo de 8 entre 0 y 32760");
        return false;
    }
    return true;
}

// Comprueba la cantidad exacta de operandos. La descripcion los nombra en el mensaje, ej. "destino, fuente".
static bool validarCantidadOperandos(const Instruccion& instruccion, size_t cantidadEsperada,
                                     const std::string& descripcionOperandos, GestorDiagnosticos& gestor) {
    std::string mnemonico = codigoOperacionATexto(instruccion.codigoOperacion);
    std::string operandosEsperados = std::to_string(cantidadEsperada) + " operando";
    if (cantidadEsperada != 1) {
        operandosEsperados += "s";
    }
    operandosEsperados += " (" + descripcionOperandos + ")";

    if (instruccion.cantidadOperandos() < cantidadEsperada) {
        gestor.agregarError(CodigosDiagnostico::kFaltanOperandos, instruccion.numeroLinea,
                            "la instruccion '" + mnemonico + "' requiere " + operandosEsperados);
        return false;
    }
    if (instruccion.cantidadOperandos() > cantidadEsperada) {
        gestor.agregarError(CodigosDiagnostico::kExcesoOperandos, instruccion.numeroLinea,
                            "la instruccion '" + mnemonico + "' solo admite " + operandosEsperados);
        return false;
    }
    return true;
}

static bool validarEtiqueta(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    if (instruccion.cantidadOperandos() > 0) {
        gestor.agregarError(CodigosDiagnostico::kExcesoOperandos, instruccion.numeroLinea,
                            "las definiciones de etiqueta no admiten operandos");
        return false;
    }
    return true;
}

static bool validarRetorno(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    if (instruccion.cantidadOperandos() > 0) {
        gestor.agregarError(CodigosDiagnostico::kExcesoOperandos, instruccion.numeroLinea,
                            "la instruccion 'ret' no admite operandos en este subconjunto");
        return false;
    }
    return true;
}

static bool validarDestinoEtiqueta(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    std::string mnemonico = codigoOperacionATexto(instruccion.codigoOperacion);
    int numeroLinea = instruccion.numeroLinea;
    if (!validarCantidadOperandos(instruccion, 1, "etiqueta destino", gestor)) {
        return false;
    }
    if (!instruccion.operando(0).esEtiqueta()) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "el operando de '" + mnemonico + "' debe ser una etiqueta valida");
        return false;
    }
    return true;
}

static bool validarStack(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    std::string mnemonico = codigoOperacionATexto(instruccion.codigoOperacion);
    int numeroLinea = instruccion.numeroLinea;
    if (!validarCantidadOperandos(instruccion, 1, "registro de 64 bits", gestor)) {
        return false;
    }

    const Operando& operando = instruccion.operando(0);
    if (operando.esInmediato()) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "la instruccion '" + mnemonico + "' no admite constantes inmediatas en este subconjunto");
        return false;
    }
    if (operando.esMemoria()) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "la instruccion '" + mnemonico + "' no admite operandos de memoria en este subconjunto");
        return false;
    }
    if (operando.esRegistro()) {
        if (esRegistroRsp(operando)) {
            gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                                "la instruccion '" + mnemonico + "' no admite rsp como registro de datos");
            return false;
        }
        return validarRegistro64(operando.valor, "el registro", numeroLinea, gestor);
    }
    gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                        "el operando de '" + mnemonico + "' debe ser un registro de 64 bits");
    return false;
}

static bool validarDestinoMovimiento(const Operando& destino, int numeroLinea, GestorDiagnosticos& gestor) {
    if (destino.esInmediato()) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "el destino de 'mov' no puede ser una constante inmediata");
        return false;
    }
    if (destino.esRegistro()) {
        return validarRegistro64(destino.valor, "el registro destino", numeroLinea, gestor);
    }
    if (destino.esMemoria()) {
        return validarMemoriaLocal(destino.memoria, numeroLinea, gestor);
    }
    gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                        "el primer operando de 'mov' debe ser un registro de destino o una referencia a memoria");
    return false;
}

static bool validarFuenteMovimiento(const Operando& fuente, const Operando& destino,
                                    int numeroLinea, GestorDiagnosticos& gestor) {
    if (fuente.esRegistro()) {
        return validarRegistro64(fuente.valor, "el registro fuente", numeroLinea, gestor);
    }
    if (fuente.esInmediato()) {
        if (destino.esMemoria()) {
            gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                                "no se admite almacenar una constante inmediata directamente en memoria en este subconjunto");
            return false;
        }
        if (!esInmediatoDeMovimiento(fuente.valorNumerico)) {
            gestor.agregarError(CodigosDiagnostico::kOperandoNoCodificable, numeroLinea,
                                "el inmediato " + fuente.valor + " no puede cargarse con una sola instruccion mov de AArch64");
            return false;
        }
        return true;
    }
    if (fuente.esMemoria()) {
        if (destino.esMemoria()) {
            gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                                "no se admite transferencia directa de memoria a memoria en mov");
            return false;
        }
        return validarMemoriaLocal(fuente.memoria, numeroLinea, gestor);
    }
    gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                        "el operando fuente de 'mov' debe ser un registro, un valor inmediato o una referencia a memoria");
    return false;
}

static bool validarFormaMovimientoConRsp(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    const Operando& destino = instruccion.operando(0);
    const Operando& fuente = instruccion.operando(1);
    // rsp solo se restablece desde el marco: con cualquier otro valor no se podria seguir la pila.
    bool fuenteEsRbp = fuente.esRegistro() && normalizarNombreRegistro(fuente.valor) == "rbp";
    if (esRegistroRsp(destino) && !fuenteEsRbp) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, instruccion.numeroLinea,
                            "mov a rsp solo admite rbp como fuente, para restablecer el marco");
        return false;
    }
    if (destino.esMemoria() && esRegistroRsp(fuente)) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, instruccion.numeroLinea,
                            "no se admite almacenar rsp directamente en memoria");
        return false;
    }
    return true;
}

static bool validarMovimiento(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    if (!validarCantidadOperandos(instruccion, 2, "destino, fuente", gestor)) {
        return false;
    }

    const Operando& destino = instruccion.operando(0);
    const Operando& fuente = instruccion.operando(1);
    if (!validarDestinoMovimiento(destino, instruccion.numeroLinea, gestor)) {
        return false;
    }
    if (!validarFuenteMovimiento(fuente, destino, instruccion.numeroLinea, gestor)) {
        return false;
    }
    return validarFormaMovimientoConRsp(instruccion, gestor);
}

static bool esOperacionLogica(const Instruccion& instruccion) {
    return instruccion.codigoOperacion == CodigoOperacion::And ||
           instruccion.codigoOperacion == CodigoOperacion::Or ||
           instruccion.codigoOperacion == CodigoOperacion::Xor;
}

// Comprueba que el inmediato fuente exista en x86-64 y quepa en la instruccion AArch64 de la operacion.
static bool validarInmediatoBinario(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    const Operando& fuente = instruccion.operando(1);
    std::string mnemonico = codigoOperacionATexto(instruccion.codigoOperacion);

    // En x86-64 solo mov admite un inmediato de 64 bits; el resto lo codifica en 32 bits con signo.
    bool cabeEn32BitsConSigno = fuente.valorNumerico >= INT32_MIN && fuente.valorNumerico <= INT32_MAX;
    if (!cabeEn32BitsConSigno) {
        gestor.agregarError(CodigosDiagnostico::kInmediatoInvalido, instruccion.numeroLinea,
                            "el inmediato " + fuente.valor + " no existe en '" + mnemonico +
                            "' de x86-64: fuera de mov, los inmediatos son de 32 bits con signo");
        return false;
    }

    if (esOperacionLogica(instruccion)) {
        if (!esInmediatoLogico(fuente.valorNumerico)) {
            gestor.agregarError(CodigosDiagnostico::kOperandoNoCodificable, instruccion.numeroLinea,
                                "el inmediato " + fuente.valor + " no es codificable en '" + mnemonico +
                                "' de AArch64: las operaciones logicas solo admiten un patron repetido "
                                "con un unico bloque contiguo de unos");
            return false;
        }
        return true;
    }

    if (!esInmediatoAritmetico(fuente.valorNumerico)) {
        gestor.agregarError(CodigosDiagnostico::kOperandoNoCodificable, instruccion.numeroLinea,
                            "el inmediato " + fuente.valor + " no es codificable en '" + mnemonico +
                            "' de AArch64: admite de 0 a 4095, o un multiplo de 4096 hasta 16773120, "
                            "con cualquier signo");
        return false;
    }
    return true;
}

// add rsp, N y sub rsp, N: las dos instrucciones que mueven rsp una cantidad elegida por el programa.
static bool esAjusteDeRsp(const Instruccion& instruccion) {
    bool esSumaOResta = instruccion.codigoOperacion == CodigoOperacion::Add ||
                        instruccion.codigoOperacion == CodigoOperacion::Sub;
    return esSumaOResta && esRegistroRsp(instruccion.operando(0));
}

static bool validarFormaBinariaConRsp(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    const Operando& destino = instruccion.operando(0);
    const Operando& fuente = instruccion.operando(1);
    std::string mnemonico = codigoOperacionATexto(instruccion.codigoOperacion);
    if (esRegistroRsp(fuente)) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, instruccion.numeroLinea,
                            "la instruccion '" + mnemonico + "' no admite rsp como registro fuente");
        return false;
    }

    // En x86-64 el destino es tambien la primera fuente, y las operaciones logicas de AArch64
    // no aceptan sp como fuente. add, sub y cmp si lo aceptan.
    if (esOperacionLogica(instruccion) && esRegistroRsp(destino)) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, instruccion.numeroLinea,
                            "la instruccion '" + mnemonico + "' no admite rsp como registro destino");
        return false;
    }

    // Para seguir la pila hay que conocer cuanto se mueve rsp: solo se admite una cantidad constante.
    if (esAjusteDeRsp(instruccion) && !fuente.esInmediato()) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, instruccion.numeroLinea,
                            "la instruccion '" + mnemonico + "' solo admite un inmediato cuando el destino es rsp");
        return false;
    }
    return true;
}

// AArch64 exige que sp sea multiplo de 16 cada vez que se usa para acceder a memoria.
static bool validarAlineacionDeRsp(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    if (!esAjusteDeRsp(instruccion)) {
        return true;
    }

    int64_t bytes = instruccion.operando(1).valorNumerico;
    if (bytes <= 0 || bytes % 16 != 0) {
        gestor.agregarError(CodigosDiagnostico::kPilaNoEquivalente, instruccion.numeroLinea,
                            "rsp solo puede moverse en multiplos positivos de 16: AArch64 exige sp alineado a 16 bytes");
        return false;
    }
    return true;
}

static bool validarOperacionConDestinoRegistro(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    std::string mnemonico = codigoOperacionATexto(instruccion.codigoOperacion);
    int numeroLinea = instruccion.numeroLinea;
    if (!validarCantidadOperandos(instruccion, 2, "destino, fuente", gestor)) {
        return false;
    }

    const Operando& destino = instruccion.operando(0);
    const Operando& fuente = instruccion.operando(1);
    if (destino.esMemoria() || fuente.esMemoria()) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "la instruccion '" + mnemonico + "' no admite operandos de memoria en este subconjunto");
        return false;
    }
    if (destino.esInmediato()) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "el destino de '" + mnemonico + "' no puede ser una constante inmediata");
        return false;
    }
    if (!destino.esRegistro()) {
        gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                            "el primer operando de '" + mnemonico + "' debe ser un registro de destino");
        return false;
    }
    if (!validarRegistro64(destino.valor, "el registro destino", numeroLinea, gestor)) {
        return false;
    }
    if (fuente.esRegistro()) {
        if (!validarRegistro64(fuente.valor, "el registro fuente", numeroLinea, gestor)) {
            return false;
        }
        return validarFormaBinariaConRsp(instruccion, gestor);
    }
    if (fuente.esInmediato()) {
        if (!validarFormaBinariaConRsp(instruccion, gestor)) {
            return false;
        }
        if (!validarInmediatoBinario(instruccion, gestor)) {
            return false;
        }
        return validarAlineacionDeRsp(instruccion, gestor);
    }
    gestor.agregarError(CodigosDiagnostico::kFormaOperandoNoSoportada, numeroLinea,
                        "el operando fuente de '" + mnemonico + "' debe ser un registro o un valor inmediato");
    return false;
}

static Diagnostico crearErrorDeInstruccionExcluida(const Instruccion& instruccion) {
    // Una instruccion construida sin texto, desde la biblioteca, no tiene mnemonico que nombrar.
    if (instruccion.mnemonico.empty()) {
        return Diagnostico::crearError(CodigosDiagnostico::kInstruccionDesconocida, instruccion.numeroLinea,
                                       "instruccion no soportada o desconocida");
    }

    Diagnostico diagnostico = Diagnostico::crearError(
        CodigosDiagnostico::kInstruccionDesconocida, instruccion.numeroLinea,
        "la instruccion '" + instruccion.mnemonico + "' no pertenece al subconjunto soportado");
    diagnostico.ayuda = explicarInstruccionExcluida(instruccion);
    return diagnostico;
}

bool Validador::validarInstruccion(const Instruccion& instruccion, GestorDiagnosticos& gestor) {
    if (instruccion.errorSintactico.has_value()) {
        gestor.agregar(*instruccion.errorSintactico);
        return false;
    }

    switch (instruccion.codigoOperacion) {
        case CodigoOperacion::Etiqueta:
            return validarEtiqueta(instruccion, gestor);
        case CodigoOperacion::Ret:
            return validarRetorno(instruccion, gestor);
        case CodigoOperacion::Jmp:
        case CodigoOperacion::Je:
        case CodigoOperacion::Jne:
        case CodigoOperacion::Jl:
        case CodigoOperacion::Jle:
        case CodigoOperacion::Jg:
        case CodigoOperacion::Jge:
        case CodigoOperacion::Call:
            return validarDestinoEtiqueta(instruccion, gestor);
        case CodigoOperacion::Push:
        case CodigoOperacion::Pop:
            return validarStack(instruccion, gestor);
        case CodigoOperacion::Mov:
            return validarMovimiento(instruccion, gestor);
        case CodigoOperacion::Add:
        case CodigoOperacion::Sub:
        case CodigoOperacion::And:
        case CodigoOperacion::Or:
        case CodigoOperacion::Xor:
        case CodigoOperacion::Cmp:
            return validarOperacionConDestinoRegistro(instruccion, gestor);
        case CodigoOperacion::Desconocido:
            gestor.agregar(crearErrorDeInstruccionExcluida(instruccion));
            return false;
        default:
            gestor.agregarError(CodigosDiagnostico::kInstruccionDesconocida, instruccion.numeroLinea,
                                "forma de instruccion no soportada");
            return false;
    }
}

static std::unordered_set<std::string> reunirEtiquetasDefinidas(const std::vector<Instruccion>& instrucciones) {
    std::unordered_set<std::string> etiquetasDefinidas;
    for (const auto& instruccion : instrucciones) {
        if (instruccion.tieneEtiqueta()) {
            etiquetasDefinidas.insert(instruccion.etiqueta);
        }
    }
    return etiquetasDefinidas;
}

// Comprueba la etiqueta que define la instruccion y la anota en etiquetasRevisadas para detectar repeticiones.
static bool validarDefinicionDeEtiqueta(const Instruccion& instruccion,
                                        std::unordered_set<std::string>& etiquetasRevisadas,
                                        GestorDiagnosticos& gestor) {
    if (!instruccion.tieneEtiqueta()) {
        return true;
    }

    bool definicionValida = true;
    if (esNombreReservadoAArch64(instruccion.etiqueta)) {
        gestor.agregarError(CodigosDiagnostico::kEtiquetaReservada, instruccion.numeroLinea,
                            "etiqueta '" + instruccion.etiqueta + "' coincide con un nombre de registro AArch64");
        definicionValida = false;
    }
    if (etiquetasRevisadas.find(instruccion.etiqueta) != etiquetasRevisadas.end()) {
        gestor.agregarError(CodigosDiagnostico::kEtiquetaDuplicada, instruccion.numeroLinea,
                            "etiqueta '" + instruccion.etiqueta + "' definida mas de una vez");
        definicionValida = false;
    }
    etiquetasRevisadas.insert(instruccion.etiqueta);
    return definicionValida;
}

// Comprueba que el destino de un salto o una llamada exista. Requiere una instruccion ya validada.
static bool validarDestinoDefinido(const Instruccion& instruccion,
                                   const std::unordered_set<std::string>& etiquetasDefinidas,
                                   GestorDiagnosticos& gestor) {
    if (!instruccion.esSalto() && !instruccion.esLlamada()) {
        return true;
    }

    const Operando& destino = instruccion.operando(0);
    if (etiquetasDefinidas.find(destino.valor) != etiquetasDefinidas.end()) {
        return true;
    }

    std::string tipoDestino = "salto";
    if (instruccion.esLlamada()) {
        tipoDestino = "llamada";
    }
    gestor.agregarError(CodigosDiagnostico::kEtiquetaNoDefinida, instruccion.numeroLinea,
                        "etiqueta de " + tipoDestino + " '" + destino.valor + "' no definida en el programa");
    return false;
}

static bool apareceAntes(const Diagnostico& primero, const Diagnostico& segundo) {
    return primero.numeroLinea < segundo.numeroLinea;
}

// Cada analisis informa por separado; se reunen en el orden de las lineas del programa.
static void agregarOrdenadosPorLinea(const GestorDiagnosticos& origen, GestorDiagnosticos& destino) {
    std::vector<Diagnostico> diagnosticos = origen.obtenerTodos();
    std::stable_sort(diagnosticos.begin(), diagnosticos.end(), apareceAntes);
    for (const auto& diagnostico : diagnosticos) {
        destino.agregar(diagnostico);
    }
}

bool Validador::validarPrograma(const std::vector<Instruccion>& instrucciones, GestorDiagnosticos& gestor) {
    // Las etiquetas se reunen antes porque un salto puede referirse a una definida mas adelante.
    std::unordered_set<std::string> etiquetasDefinidas = reunirEtiquetasDefinidas(instrucciones);
    std::unordered_set<std::string> etiquetasRevisadas;
    bool todoValido = true;

    // Un unico recorrido mantiene los diagnosticos en el orden de las lineas del programa.
    for (const auto& instruccion : instrucciones) {
        bool etiquetaValida = validarDefinicionDeEtiqueta(instruccion, etiquetasRevisadas, gestor);
        bool instruccionValida = validarInstruccion(instruccion, gestor);

        bool destinoDefinido = true;
        if (instruccionValida) {
            destinoDefinido = validarDestinoDefinido(instruccion, etiquetasDefinidas, gestor);
        }

        if (!etiquetaValida || !instruccionValida || !destinoDefinido) {
            todoValido = false;
        }
    }

    // Los analisis por caminos necesitan instrucciones bien formadas y destinos definidos:
    // solo se aplican cuando el programa no tiene errores previos.
    if (todoValido) {
        GestorDiagnosticos diagnosticosDeCaminos;
        bool flagsValidas = validarFlagsDeSaltos(instrucciones, diagnosticosDeCaminos);
        bool pilaValida = validarUsoDeLaPila(instrucciones, diagnosticosDeCaminos);
        agregarOrdenadosPorLinea(diagnosticosDeCaminos, gestor);
        todoValido = flagsValidas && pilaValida;
    }
    return todoValido;
}
