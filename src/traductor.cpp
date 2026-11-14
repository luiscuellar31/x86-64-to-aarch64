#include "traductor.hpp"
#include "analizador_sintactico.hpp"
#include "validador.hpp"
#include "tabla_registros.hpp"
#include <sstream>

// El texto del literal no se copia a la salida: el ensamblador AArch64 leeria "010" como octal.
// Se emite su valor, en hexadecimal cuando el programa de origen lo escribio asi.
static OperandoAArch64 crearInmediatoDestino(const Operando& inmediatoOrigen) {
    bool origenEsHexadecimal = inmediatoOrigen.valor.find_first_of("xX") != std::string::npos;
    if (origenEsHexadecimal) {
        return OperandoAArch64::crearInmediatoHexadecimal(inmediatoOrigen.valorNumerico);
    }
    return OperandoAArch64::crearInmediato(inmediatoOrigen.valorNumerico);
}

static InstruccionAArch64 traducirEtiqueta(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Etiqueta, instruccion.numeroLinea);
    instruccionDestino.etiqueta = instruccion.etiqueta;

    mapeoSalida.reglaId = "ETIQUETA";
    mapeoSalida.explicacionCorta = "Definicion de etiqueta simbolica.";
    mapeoSalida.codigoOrigen = instruccion.etiqueta + ":";
    return instruccionDestino;
}

static InstruccionAArch64 traducirRetorno(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Ret, instruccion.numeroLinea);

    mapeoSalida.reglaId = "RET_SIMPLE";
    mapeoSalida.explicacionCorta = "Retorno de funcion; en AArch64 bifurca a la direccion guardada en link register (x30/lr).";
    mapeoSalida.codigoOrigen = "ret";
    return instruccionDestino;
}

// Una fila por salto: el mnemonico x86-64, su equivalente AArch64 y la regla didactica.
struct ReglaSalto {
    CodigoOperacion saltoX86;
    CodigoOperacionAArch64 saltoAArch64;
    std::string reglaId;
    std::string explicacion;
};

static const std::vector<ReglaSalto> kReglasSalto = {
    {CodigoOperacion::Jmp, CodigoOperacionAArch64::B, "JUMP_UNCOND",
     "Salto incondicional relativo; se traduce a 'b' (branch) en AArch64."},
    {CodigoOperacion::Je, CodigoOperacionAArch64::BEq, "JUMP_COND_EQ",
     "Salto condicional por igualdad / cero (ZF=1); se traduce a 'b.eq' en AArch64."},
    {CodigoOperacion::Jne, CodigoOperacionAArch64::BNe, "JUMP_COND_NE",
     "Salto condicional por no igualdad / no cero (ZF=0); se traduce a 'b.ne' en AArch64."},
    {CodigoOperacion::Jl, CodigoOperacionAArch64::BLt, "JUMP_COND_LT",
     "Salto condicional si menor con signo (SF != OF); se traduce a 'b.lt' en AArch64."},
    {CodigoOperacion::Jle, CodigoOperacionAArch64::BLe, "JUMP_COND_LE",
     "Salto condicional si menor o igual con signo (ZF=1 o SF != OF); se traduce a 'b.le' en AArch64."},
    {CodigoOperacion::Jg, CodigoOperacionAArch64::BGt, "JUMP_COND_GT",
     "Salto condicional si mayor con signo (ZF=0 y SF == OF); se traduce a 'b.gt' en AArch64."},
    {CodigoOperacion::Jge, CodigoOperacionAArch64::BGe, "JUMP_COND_GE",
     "Salto condicional si mayor o igual con signo (SF == OF); se traduce a 'b.ge' en AArch64."}
};

static InstruccionAArch64 traducirSalto(const Instruccion& instruccion, const ReglaSalto& regla,
                                        MapeoTraduccion& mapeoSalida) {
    std::string etiquetaDestino = instruccion.operando(0).valor;

    InstruccionAArch64 instruccionDestino(regla.saltoAArch64, instruccion.numeroLinea);
    instruccionDestino.agregarOperando(OperandoAArch64::crearEtiqueta(etiquetaDestino));

    mapeoSalida.reglaId = regla.reglaId;
    mapeoSalida.explicacionCorta = regla.explicacion;
    mapeoSalida.codigoOrigen = codigoOperacionATexto(instruccion.codigoOperacion) + " " + etiquetaDestino;
    return instruccionDestino;
}

static InstruccionAArch64 traducirPush(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Str, instruccion.numeroLinea);
    std::string registroX86 = instruccion.operando(0).valor;
    std::string registroAArch64 = obtenerEquivalenteAArch64(registroX86);

    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroAArch64));
    instruccionDestino.agregarOperando(OperandoAArch64::crearMemoria("sp", -16, ModoIndexadoAArch64::PreIndexado));

    mapeoSalida.reglaId = "STACK_PUSH_REG";
    mapeoSalida.explicacionCorta = "En AArch64 no existe instruccion 'push'; se traduce a 'str " + registroAArch64 + ", [sp, #-16]!' con pre-indexado para preservar la alineacion de 16 bytes de AAPCS64.";
    mapeoSalida.codigoOrigen = "push " + registroX86;
    return instruccionDestino;
}

static InstruccionAArch64 traducirPop(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Ldr, instruccion.numeroLinea);
    std::string registroX86 = instruccion.operando(0).valor;
    std::string registroAArch64 = obtenerEquivalenteAArch64(registroX86);

    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroAArch64));
    instruccionDestino.agregarOperando(OperandoAArch64::crearMemoria("sp", 16, ModoIndexadoAArch64::PostIndexado));

    mapeoSalida.reglaId = "STACK_POP_REG";
    mapeoSalida.explicacionCorta = "En AArch64 no existe instruccion 'pop'; se traduce a 'ldr " + registroAArch64 + ", [sp], #16' con post-indexado restaurando el registro y el puntero de pila alineado.";
    mapeoSalida.codigoOrigen = "pop " + registroX86;
    return instruccionDestino;
}

static InstruccionAArch64 traducirMovimiento(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    const Operando& operandoDestino = instruccion.operando(0);
    const Operando& operandoFuente = instruccion.operando(1);
    std::string registroDestinoX86 = operandoDestino.valor;
    std::string registroDestinoAArch64;
    if (operandoDestino.esRegistro()) {
        registroDestinoAArch64 = obtenerEquivalenteAArch64(registroDestinoX86);
    }

    if (operandoDestino.esRegistro() && operandoFuente.esMemoria()) {
        // Carga de memoria a registro: ldr xD, [xN, #offset]
        InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Ldr, instruccion.numeroLinea);
        std::string registroBaseAArch64 = obtenerEquivalenteAArch64(operandoFuente.memoria.registroBase);

        instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroDestinoAArch64));
        instruccionDestino.agregarOperando(OperandoAArch64::crearMemoria(registroBaseAArch64, operandoFuente.memoria.desplazamiento));

        mapeoSalida.reglaId = "MEM_LOAD_STACK";
        mapeoSalida.explicacionCorta = "Carga de memoria local del stack a registro (ldr) con direccion base " + registroBaseAArch64 + ".";
        mapeoSalida.codigoOrigen = "mov " + registroDestinoX86 + ", " + operandoFuente.memoria.aTexto();
        return instruccionDestino;
    }

    if (operandoDestino.esMemoria() && operandoFuente.esRegistro()) {
        // Almacenamiento de registro a memoria: str xS, [xN, #offset]
        InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Str, instruccion.numeroLinea);
        std::string registroFuenteX86 = operandoFuente.valor;
        std::string registroFuenteAArch64 = obtenerEquivalenteAArch64(registroFuenteX86);
        std::string registroBaseAArch64 = obtenerEquivalenteAArch64(operandoDestino.memoria.registroBase);

        // En AArch64 str, el primer operando es el registro fuente y el segundo es la ubicacion de memoria destino
        instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroFuenteAArch64));
        instruccionDestino.agregarOperando(OperandoAArch64::crearMemoria(registroBaseAArch64, operandoDestino.memoria.desplazamiento));

        mapeoSalida.reglaId = "MEM_STORE_STACK";
        mapeoSalida.explicacionCorta = "Almacenamiento de registro a memoria local del stack (str) con direccion base " + registroBaseAArch64 + ".";
        mapeoSalida.codigoOrigen = "mov " + operandoDestino.memoria.aTexto() + ", " + registroFuenteX86;
        return instruccionDestino;
    }

    // Movimiento a registro (reg <- reg o reg <- imm)
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Mov, instruccion.numeroLinea);
    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroDestinoAArch64));

    if (operandoFuente.esRegistro()) {
        std::string registroFuenteAArch64 = obtenerEquivalenteAArch64(operandoFuente.valor);
        instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroFuenteAArch64));

        mapeoSalida.reglaId = "MOV_REG_REG";
        mapeoSalida.explicacionCorta = "Copia directa de 64 bits entre registros.";
    } else {
        instruccionDestino.agregarOperando(crearInmediatoDestino(operandoFuente));

        mapeoSalida.reglaId = "MOV_REG_IMM";
        mapeoSalida.explicacionCorta = "Carga de constante inmediata en registro de 64 bits.";
    }

    mapeoSalida.codigoOrigen = "mov " + registroDestinoX86 + ", " + operandoFuente.valor;
    return instruccionDestino;
}

// Una fila por operacion de dos operandos de x86-64 que en AArch64 se escribe con tres.
// Cada fila tiene dos reglas: fuente en registro y fuente inmediata.
struct ReglaOperacionBinaria {
    CodigoOperacion operacionX86;
    CodigoOperacionAArch64 operacionAArch64;
    std::string reglaConRegistro;
    std::string explicacionConRegistro;
    std::string reglaConInmediato;
    std::string explicacionConInmediato;
};

static const std::vector<ReglaOperacionBinaria> kReglasBinarias = {
    {CodigoOperacion::Add, CodigoOperacionAArch64::Add,
     "ARITH_ADD_REG", "x86-64 usa destino destructivo de 2 operandos; AArch64 requiere tres operandos explicitos (destino, fuente1, fuente2).",
     "ARITH_ADD_IMM", "Suma inmediata con tres operandos explicitos en AArch64."},
    {CodigoOperacion::Sub, CodigoOperacionAArch64::Sub,
     "ARITH_SUB_REG", "Resta de registros con tres operandos explicitos en AArch64 (destino = fuente1 - fuente2).",
     "ARITH_SUB_IMM", "Resta de constante inmediata con tres operandos explicitos en AArch64."},
    {CodigoOperacion::And, CodigoOperacionAArch64::And,
     "LOGIC_AND_REG", "Operacion logica AND bit a bit con tres operandos explicitos en AArch64.",
     "LOGIC_AND_IMM", "Operacion logica AND bit a bit con constante inmediata en AArch64."},
    {CodigoOperacion::Or, CodigoOperacionAArch64::Orr,
     "LOGIC_OR_REG", "Operacion logica OR inclusiva bit a bit; en AArch64 el mnemonico es 'orr' con tres operandos explicitos.",
     "LOGIC_OR_IMM", "Operacion logica OR inclusiva con constante inmediata; en AArch64 el mnemonico es 'orr'."},
    {CodigoOperacion::Xor, CodigoOperacionAArch64::Eor,
     "LOGIC_XOR_REG", "Operacion logica XOR (OR exclusiva); en AArch64 el mnemonico es 'eor' con tres operandos explicitos.",
     "LOGIC_XOR_IMM", "Operacion logica XOR con constante inmediata; en AArch64 el mnemonico es 'eor'."}
};

static InstruccionAArch64 traducirOperacionBinaria(const Instruccion& instruccion, const ReglaOperacionBinaria& regla,
                                                   MapeoTraduccion& mapeoSalida) {
    const Operando& operandoDestino = instruccion.operando(0);
    const Operando& operandoFuente = instruccion.operando(1);
    std::string registroDestinoX86 = operandoDestino.valor;
    std::string registroDestinoAArch64 = obtenerEquivalenteAArch64(registroDestinoX86);

    InstruccionAArch64 instruccionDestino(regla.operacionAArch64, instruccion.numeroLinea);
    // En AArch64: operacion destino, fuente1, fuente2. El destino de x86-64 es tambien la primera fuente.
    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroDestinoAArch64));
    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroDestinoAArch64));

    if (operandoFuente.esRegistro()) {
        std::string registroFuenteAArch64 = obtenerEquivalenteAArch64(operandoFuente.valor);
        instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroFuenteAArch64));

        mapeoSalida.reglaId = regla.reglaConRegistro;
        mapeoSalida.explicacionCorta = regla.explicacionConRegistro;
    } else {
        instruccionDestino.agregarOperando(crearInmediatoDestino(operandoFuente));

        mapeoSalida.reglaId = regla.reglaConInmediato;
        mapeoSalida.explicacionCorta = regla.explicacionConInmediato;
    }

    mapeoSalida.codigoOrigen = codigoOperacionATexto(instruccion.codigoOperacion) + " " +
                               registroDestinoX86 + ", " + operandoFuente.valor;
    return instruccionDestino;
}

static InstruccionAArch64 traducirComparacion(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    const Operando& operandoDestino = instruccion.operando(0);
    const Operando& operandoFuente = instruccion.operando(1);
    std::string registroDestinoX86 = operandoDestino.valor;
    std::string registroDestinoAArch64 = obtenerEquivalenteAArch64(registroDestinoX86);

    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Cmp, instruccion.numeroLinea);
    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroDestinoAArch64));

    if (operandoFuente.esRegistro()) {
        std::string registroFuenteAArch64 = obtenerEquivalenteAArch64(operandoFuente.valor);
        instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroFuenteAArch64));

        mapeoSalida.reglaId = "COND_CMP_REG";
        mapeoSalida.explicacionCorta = "Comparacion entre registros de 64 bits; en AArch64 es un alias de 'subs xzr, xD, xS' que actualiza flags NZCV.";
    } else {
        instruccionDestino.agregarOperando(crearInmediatoDestino(operandoFuente));

        mapeoSalida.reglaId = "COND_CMP_IMM";
        mapeoSalida.explicacionCorta = "Comparacion de registro con constante inmediata; en AArch64 actualiza flags NZCV descartando el resultado.";
    }

    mapeoSalida.codigoOrigen = "cmp " + registroDestinoX86 + ", " + operandoFuente.valor;
    return instruccionDestino;
}

static std::vector<InstruccionAArch64> traducirLlamada(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    InstruccionAArch64 guardarEnlace(CodigoOperacionAArch64::Str, instruccion.numeroLinea);
    guardarEnlace.agregarOperando(OperandoAArch64::crearRegistro("x30"));
    guardarEnlace.agregarOperando(OperandoAArch64::crearMemoria("sp", -16, ModoIndexadoAArch64::PreIndexado));

    InstruccionAArch64 llamada(CodigoOperacionAArch64::Bl, instruccion.numeroLinea);
    llamada.agregarOperando(OperandoAArch64::crearEtiqueta(instruccion.operando(0).valor));

    InstruccionAArch64 restaurarEnlace(CodigoOperacionAArch64::Ldr, instruccion.numeroLinea);
    restaurarEnlace.agregarOperando(OperandoAArch64::crearRegistro("x30"));
    restaurarEnlace.agregarOperando(OperandoAArch64::crearMemoria("sp", 16, ModoIndexadoAArch64::PostIndexado));

    mapeoSalida.reglaId = "CALL_DIRECT";
    mapeoSalida.explicacionCorta = "Guarda x30 en un bloque de 16 bytes antes de bl y lo restaura al volver; conserva el retorno del llamante y la alineacion previa de sp.";
    mapeoSalida.codigoOrigen = "call " + instruccion.operando(0).valor;
    return {guardarEnlace, llamada, restaurarEnlace};
}

static InstruccionAArch64 traducirInstruccionBase(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    for (const ReglaOperacionBinaria& regla : kReglasBinarias) {
        if (regla.operacionX86 == instruccion.codigoOperacion) {
            return traducirOperacionBinaria(instruccion, regla, mapeoSalida);
        }
    }
    for (const ReglaSalto& regla : kReglasSalto) {
        if (regla.saltoX86 == instruccion.codigoOperacion) {
            return traducirSalto(instruccion, regla, mapeoSalida);
        }
    }

    switch (instruccion.codigoOperacion) {
        case CodigoOperacion::Etiqueta:
            return traducirEtiqueta(instruccion, mapeoSalida);
        case CodigoOperacion::Ret:
            return traducirRetorno(instruccion, mapeoSalida);
        case CodigoOperacion::Push:
            return traducirPush(instruccion, mapeoSalida);
        case CodigoOperacion::Pop:
            return traducirPop(instruccion, mapeoSalida);
        case CodigoOperacion::Mov:
            return traducirMovimiento(instruccion, mapeoSalida);
        case CodigoOperacion::Cmp:
            return traducirComparacion(instruccion, mapeoSalida);
        default:
            mapeoSalida.reglaId = "DESCONOCIDO";
            mapeoSalida.explicacionCorta = "Instruccion no reconocida.";
            return InstruccionAArch64(CodigoOperacionAArch64::Desconocido, instruccion.numeroLinea);
    }
}

std::vector<InstruccionAArch64> Traductor::traducirInstruccion(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    mapeoSalida.lineaOrigenX86 = instruccion.numeroLinea;
    std::vector<InstruccionAArch64> secuencia;
    if (instruccion.esLlamada()) {
        secuencia = traducirLlamada(instruccion, mapeoSalida);
    } else {
        secuencia.push_back(traducirInstruccionBase(instruccion, mapeoSalida));
    }

    // Una etiqueta en call debe apuntar al guardado del enlace, antes de bl.
    if (instruccion.tieneEtiqueta() && !instruccion.esEtiquetaPura()) {
        secuencia.front().etiqueta = instruccion.etiqueta;
        mapeoSalida.codigoOrigen = instruccion.etiqueta + ": " + mapeoSalida.codigoOrigen;
    }

    mapeoSalida.codigoDestino.clear();
    for (auto& instruccionDestino : secuencia) {
        if (!mapeoSalida.codigoDestino.empty()) {
            mapeoSalida.codigoDestino += "\n";
        }
        mapeoSalida.codigoDestino += instruccionDestino.emitirTexto();
        instruccionDestino.reglaId = mapeoSalida.reglaId;
        instruccionDestino.explicacion = mapeoSalida.explicacionCorta;
    }
    return secuencia;
}

ResultadoTraduccion Traductor::traducirInstrucciones(const std::vector<Instruccion>& instrucciones) {
    ResultadoTraduccion resultado;
    resultado.irOrigen = instrucciones;
    GestorDiagnosticos gestor;

    // Paso 1: Validacion semantica de todo el programa
    bool esValido = Validador::validarPrograma(instrucciones, gestor);
    if (!esValido) {
        for (const auto& diagnostico : gestor.obtenerTodos()) {
            resultado.agregarDiagnostico(diagnostico);
        }
        resultado.exito = false;
        return resultado;
    }

    // Paso 2: Generacion y mapeo determinista hacia AArch64
    std::stringstream codigoEmitido;
    int lineaAArch64Actual = 1;

    for (const auto& instruccionOrigen : instrucciones) {
        MapeoTraduccion mapeo;
        std::vector<InstruccionAArch64> secuencia = traducirInstruccion(instruccionOrigen, mapeo);

        for (const auto& instruccionDestino : secuencia) {
            std::string textoLinea = instruccionDestino.emitirTexto();
            if (!instruccionDestino.esEtiquetaPura()) {
                codigoEmitido << "    " << textoLinea << "\n";
            } else {
                codigoEmitido << textoLinea << "\n";
            }

            mapeo.lineasDestinoAArch64.push_back(lineaAArch64Actual);
            resultado.irDestino.push_back(instruccionDestino);
            lineaAArch64Actual++;
        }
        resultado.agregarMapeo(mapeo);
    }

    resultado.codigoGenerado = codigoEmitido.str();
    resultado.exito = true;
    return resultado;
}

ResultadoTraduccion Traductor::traducir(const std::string& codigoFuente) {
    std::vector<Instruccion> instrucciones = AnalizadorSintactico::analizarPrograma(codigoFuente);
    return traducirInstrucciones(instrucciones);
}
