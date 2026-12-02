#include "traductor.hpp"
#include "analizador_sintactico.hpp"
#include "validador.hpp"
#include "tabla_registros.hpp"
#include <sstream>

// push, pop y call mueven sp en bloques de 16 bytes y no de 8 como x86-64:
// AArch64 exige que sp este alineado a 16 bytes cada vez que se usa para acceder a memoria.
static const int64_t kBytesBloquePila = 16;

// El texto del literal no se copia a la salida: el ensamblador AArch64 leeria "010" como octal.
// Se emite su valor, en hexadecimal cuando el programa de origen lo escribio asi.
static OperandoAArch64 crearInmediatoDestino(const Operando& inmediatoOrigen) {
    bool origenEsHexadecimal = inmediatoOrigen.valor.find_first_of("xX") != std::string::npos;
    if (origenEsHexadecimal) {
        return OperandoAArch64::crearInmediatoHexadecimal(inmediatoOrigen.valorNumerico);
    }
    return OperandoAArch64::crearInmediato(inmediatoOrigen.valorNumerico);
}

// Texto x86-64 de la instruccion tal como se muestra en los mapeos: "etiqueta: mnemonico op1, op2".
static std::string textoOrigenX86(const Instruccion& instruccion) {
    if (instruccion.esEtiquetaPura()) {
        return instruccion.etiqueta + ":";
    }

    std::string texto = codigoOperacionATexto(instruccion.codigoOperacion);
    for (size_t indice = 0; indice < instruccion.cantidadOperandos(); ++indice) {
        if (indice == 0) {
            texto += " ";
        } else {
            texto += ", ";
        }

        const Operando& operando = instruccion.operando(indice);
        if (operando.esMemoria()) {
            texto += operando.memoria.aTexto();
        } else {
            texto += operando.valor;
        }
    }

    if (instruccion.tieneEtiqueta()) {
        texto = instruccion.etiqueta + ": " + texto;
    }
    return texto;
}

// Registros x86-64 de los operandos de la instruccion, cada uno con su equivalente AArch64.
static std::vector<CorrespondenciaRegistro> reunirRegistrosUsados(const Instruccion& instruccion) {
    std::vector<CorrespondenciaRegistro> registros;
    for (size_t indice = 0; indice < instruccion.cantidadOperandos(); ++indice) {
        const Operando& operando = instruccion.operando(indice);

        std::string registroX86;
        if (operando.esRegistro()) {
            registroX86 = normalizarNombreRegistro(operando.valor);
        } else if (operando.esMemoria()) {
            registroX86 = normalizarNombreRegistro(operando.memoria.registroBase);
        } else {
            continue;
        }

        // En "xor rax, rax" el registro aparece dos veces y se informa una sola.
        bool yaIncluido = false;
        for (const auto& registro : registros) {
            if (registro.registroX86 == registroX86) {
                yaIncluido = true;
            }
        }
        if (!yaIncluido) {
            registros.push_back({registroX86, obtenerEquivalenteAArch64(registroX86)});
        }
    }
    return registros;
}

// Resultado de aplicar una regla de traduccion: las instrucciones AArch64 emitidas y su justificacion didactica.
struct ReglaAplicada {
    std::vector<InstruccionAArch64> instrucciones;
    std::string reglaId;
    std::string explicacion;
};

static ReglaAplicada traducirEtiqueta(const Instruccion& instruccion) {
    ReglaAplicada reglaAplicada;
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Etiqueta, instruccion.numeroLinea);
    instruccionDestino.etiqueta = instruccion.etiqueta;

    reglaAplicada.reglaId = "ETIQUETA";
    reglaAplicada.explicacion = "Definicion de etiqueta simbolica.";
    reglaAplicada.instrucciones.push_back(instruccionDestino);
    return reglaAplicada;
}

static ReglaAplicada traducirRetorno(const Instruccion& instruccion) {
    ReglaAplicada reglaAplicada;
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Ret, instruccion.numeroLinea);

    reglaAplicada.reglaId = "RET_SIMPLE";
    reglaAplicada.explicacion = "Retorno de funcion; en AArch64 bifurca a la direccion guardada en link register (x30/lr).";
    reglaAplicada.instrucciones.push_back(instruccionDestino);
    return reglaAplicada;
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

static ReglaAplicada traducirSalto(const Instruccion& instruccion, const ReglaSalto& regla) {
    ReglaAplicada reglaAplicada;
    std::string etiquetaDestino = instruccion.operando(0).valor;

    InstruccionAArch64 instruccionDestino(regla.saltoAArch64, instruccion.numeroLinea);
    instruccionDestino.agregarOperando(OperandoAArch64::crearEtiqueta(etiquetaDestino));

    reglaAplicada.reglaId = regla.reglaId;
    reglaAplicada.explicacion = regla.explicacion;
    reglaAplicada.instrucciones.push_back(instruccionDestino);
    return reglaAplicada;
}

static ReglaAplicada traducirPush(const Instruccion& instruccion) {
    ReglaAplicada reglaAplicada;
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Str, instruccion.numeroLinea);
    std::string registroX86 = instruccion.operando(0).valor;
    std::string registroAArch64 = obtenerEquivalenteAArch64(registroX86);

    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroAArch64));
    instruccionDestino.agregarOperando(OperandoAArch64::crearMemoria("sp", -kBytesBloquePila, ModoIndexadoAArch64::PreIndexado));

    reglaAplicada.reglaId = "STACK_PUSH_REG";
    reglaAplicada.explicacion = "En AArch64 no existe instruccion 'push'; se traduce a 'str " + registroAArch64 + ", [sp, #-16]!' con pre-indexado para preservar la alineacion de 16 bytes de AAPCS64.";
    reglaAplicada.instrucciones.push_back(instruccionDestino);
    return reglaAplicada;
}

static ReglaAplicada traducirPop(const Instruccion& instruccion) {
    ReglaAplicada reglaAplicada;
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Ldr, instruccion.numeroLinea);
    std::string registroX86 = instruccion.operando(0).valor;
    std::string registroAArch64 = obtenerEquivalenteAArch64(registroX86);

    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroAArch64));
    instruccionDestino.agregarOperando(OperandoAArch64::crearMemoria("sp", kBytesBloquePila, ModoIndexadoAArch64::PostIndexado));

    reglaAplicada.reglaId = "STACK_POP_REG";
    reglaAplicada.explicacion = "En AArch64 no existe instruccion 'pop'; se traduce a 'ldr " + registroAArch64 + ", [sp], #16' con post-indexado restaurando el registro y el puntero de pila alineado.";
    reglaAplicada.instrucciones.push_back(instruccionDestino);
    return reglaAplicada;
}

// mov reg, [base + desplazamiento]  ->  ldr xD, [xN, #desplazamiento]
static ReglaAplicada traducirCargaDesdeMemoria(const Instruccion& instruccion) {
    const Operando& operandoDestino = instruccion.operando(0);
    const OperandoMemoria& memoriaFuente = instruccion.operando(1).memoria;
    std::string registroDestinoAArch64 = obtenerEquivalenteAArch64(operandoDestino.valor);
    std::string registroBaseAArch64 = obtenerEquivalenteAArch64(memoriaFuente.registroBase);

    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Ldr, instruccion.numeroLinea);
    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroDestinoAArch64));
    instruccionDestino.agregarOperando(OperandoAArch64::crearMemoria(registroBaseAArch64, memoriaFuente.desplazamiento));

    ReglaAplicada reglaAplicada;
    reglaAplicada.instrucciones.push_back(instruccionDestino);
    reglaAplicada.reglaId = "MEM_LOAD_STACK";
    reglaAplicada.explicacion = "Carga de memoria local del stack a registro (ldr) con direccion base " + registroBaseAArch64 + ".";
    return reglaAplicada;
}

// mov [base + desplazamiento], reg  ->  str xS, [xN, #desplazamiento]
static ReglaAplicada traducirAlmacenamientoEnMemoria(const Instruccion& instruccion) {
    const OperandoMemoria& memoriaDestino = instruccion.operando(0).memoria;
    const Operando& operandoFuente = instruccion.operando(1);
    std::string registroFuenteAArch64 = obtenerEquivalenteAArch64(operandoFuente.valor);
    std::string registroBaseAArch64 = obtenerEquivalenteAArch64(memoriaDestino.registroBase);

    // En str el orden se invierte respecto a x86-64: primero el registro fuente y despues la memoria destino.
    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Str, instruccion.numeroLinea);
    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroFuenteAArch64));
    instruccionDestino.agregarOperando(OperandoAArch64::crearMemoria(registroBaseAArch64, memoriaDestino.desplazamiento));

    ReglaAplicada reglaAplicada;
    reglaAplicada.instrucciones.push_back(instruccionDestino);
    reglaAplicada.reglaId = "MEM_STORE_STACK";
    reglaAplicada.explicacion = "Almacenamiento de registro a memoria local del stack (str) con direccion base " + registroBaseAArch64 + ".";
    return reglaAplicada;
}

// mov reg, reg  ->  mov xD, xS        mov reg, inmediato  ->  mov xD, #inmediato
static ReglaAplicada traducirMovimientoARegistro(const Instruccion& instruccion) {
    const Operando& operandoDestino = instruccion.operando(0);
    const Operando& operandoFuente = instruccion.operando(1);
    std::string registroDestinoAArch64 = obtenerEquivalenteAArch64(operandoDestino.valor);

    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Mov, instruccion.numeroLinea);
    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroDestinoAArch64));

    ReglaAplicada reglaAplicada;
    if (operandoFuente.esRegistro()) {
        std::string registroFuenteAArch64 = obtenerEquivalenteAArch64(operandoFuente.valor);
        instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroFuenteAArch64));

        reglaAplicada.reglaId = "MOV_REG_REG";
        reglaAplicada.explicacion = "Copia directa de 64 bits entre registros.";
    } else {
        instruccionDestino.agregarOperando(crearInmediatoDestino(operandoFuente));

        reglaAplicada.reglaId = "MOV_REG_IMM";
        reglaAplicada.explicacion = "Carga de constante inmediata en registro de 64 bits.";
    }

    reglaAplicada.instrucciones.push_back(instruccionDestino);
    return reglaAplicada;
}

static ReglaAplicada traducirMovimiento(const Instruccion& instruccion) {
    const Operando& operandoDestino = instruccion.operando(0);
    const Operando& operandoFuente = instruccion.operando(1);

    if (operandoDestino.esRegistro() && operandoFuente.esMemoria()) {
        return traducirCargaDesdeMemoria(instruccion);
    }
    if (operandoDestino.esMemoria() && operandoFuente.esRegistro()) {
        return traducirAlmacenamientoEnMemoria(instruccion);
    }
    return traducirMovimientoARegistro(instruccion);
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

static ReglaAplicada traducirOperacionBinaria(const Instruccion& instruccion, const ReglaOperacionBinaria& regla) {
    ReglaAplicada reglaAplicada;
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

        reglaAplicada.reglaId = regla.reglaConRegistro;
        reglaAplicada.explicacion = regla.explicacionConRegistro;
    } else {
        instruccionDestino.agregarOperando(crearInmediatoDestino(operandoFuente));

        reglaAplicada.reglaId = regla.reglaConInmediato;
        reglaAplicada.explicacion = regla.explicacionConInmediato;
    }

    reglaAplicada.instrucciones.push_back(instruccionDestino);
    return reglaAplicada;
}

static ReglaAplicada traducirComparacion(const Instruccion& instruccion) {
    ReglaAplicada reglaAplicada;
    const Operando& operandoDestino = instruccion.operando(0);
    const Operando& operandoFuente = instruccion.operando(1);
    std::string registroDestinoX86 = operandoDestino.valor;
    std::string registroDestinoAArch64 = obtenerEquivalenteAArch64(registroDestinoX86);

    InstruccionAArch64 instruccionDestino(CodigoOperacionAArch64::Cmp, instruccion.numeroLinea);
    instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroDestinoAArch64));

    if (operandoFuente.esRegistro()) {
        std::string registroFuenteAArch64 = obtenerEquivalenteAArch64(operandoFuente.valor);
        instruccionDestino.agregarOperando(OperandoAArch64::crearRegistro(registroFuenteAArch64));

        reglaAplicada.reglaId = "COND_CMP_REG";
        reglaAplicada.explicacion = "Comparacion entre registros de 64 bits; en AArch64 es un alias de 'subs xzr, xD, xS' que actualiza flags NZCV.";
    } else {
        instruccionDestino.agregarOperando(crearInmediatoDestino(operandoFuente));

        reglaAplicada.reglaId = "COND_CMP_IMM";
        reglaAplicada.explicacion = "Comparacion de registro con constante inmediata; en AArch64 actualiza flags NZCV descartando el resultado.";
    }

    reglaAplicada.instrucciones.push_back(instruccionDestino);
    return reglaAplicada;
}

static ReglaAplicada traducirLlamada(const Instruccion& instruccion) {
    ReglaAplicada reglaAplicada;
    InstruccionAArch64 guardarEnlace(CodigoOperacionAArch64::Str, instruccion.numeroLinea);
    guardarEnlace.agregarOperando(OperandoAArch64::crearRegistro("x30"));
    guardarEnlace.agregarOperando(OperandoAArch64::crearMemoria("sp", -kBytesBloquePila, ModoIndexadoAArch64::PreIndexado));

    InstruccionAArch64 llamada(CodigoOperacionAArch64::Bl, instruccion.numeroLinea);
    llamada.agregarOperando(OperandoAArch64::crearEtiqueta(instruccion.operando(0).valor));

    InstruccionAArch64 restaurarEnlace(CodigoOperacionAArch64::Ldr, instruccion.numeroLinea);
    restaurarEnlace.agregarOperando(OperandoAArch64::crearRegistro("x30"));
    restaurarEnlace.agregarOperando(OperandoAArch64::crearMemoria("sp", kBytesBloquePila, ModoIndexadoAArch64::PostIndexado));

    reglaAplicada.reglaId = "CALL_DIRECT";
    reglaAplicada.explicacion = "Guarda x30 en un bloque de 16 bytes antes de bl y lo restaura al volver; conserva el retorno del llamante y la alineacion previa de sp.";
    reglaAplicada.instrucciones = {guardarEnlace, llamada, restaurarEnlace};
    return reglaAplicada;
}

static ReglaAplicada aplicarRegla(const Instruccion& instruccion) {
    for (const ReglaOperacionBinaria& regla : kReglasBinarias) {
        if (regla.operacionX86 == instruccion.codigoOperacion) {
            return traducirOperacionBinaria(instruccion, regla);
        }
    }
    for (const ReglaSalto& regla : kReglasSalto) {
        if (regla.saltoX86 == instruccion.codigoOperacion) {
            return traducirSalto(instruccion, regla);
        }
    }

    switch (instruccion.codigoOperacion) {
        case CodigoOperacion::Etiqueta:
            return traducirEtiqueta(instruccion);
        case CodigoOperacion::Ret:
            return traducirRetorno(instruccion);
        case CodigoOperacion::Push:
            return traducirPush(instruccion);
        case CodigoOperacion::Pop:
            return traducirPop(instruccion);
        case CodigoOperacion::Mov:
            return traducirMovimiento(instruccion);
        case CodigoOperacion::Cmp:
            return traducirComparacion(instruccion);
        case CodigoOperacion::Call:
            return traducirLlamada(instruccion);
        default: {
            ReglaAplicada reglaAplicada;
            reglaAplicada.instrucciones.push_back(
                InstruccionAArch64(CodigoOperacionAArch64::Desconocido, instruccion.numeroLinea));
            reglaAplicada.reglaId = "DESCONOCIDO";
            reglaAplicada.explicacion = "Instruccion no reconocida.";
            return reglaAplicada;
        }
    }
}

std::vector<InstruccionAArch64> Traductor::traducirInstruccion(const Instruccion& instruccion, MapeoTraduccion& mapeoSalida) {
    ReglaAplicada reglaAplicada = aplicarRegla(instruccion);
    std::vector<InstruccionAArch64>& secuencia = reglaAplicada.instrucciones;

    // La etiqueta acompaña a la primera instruccion; en call debe apuntar al guardado del enlace, antes de bl.
    if (instruccion.tieneEtiqueta() && !instruccion.esEtiquetaPura()) {
        secuencia.front().etiqueta = instruccion.etiqueta;
    }

    mapeoSalida.lineaOrigenX86 = instruccion.numeroLinea;
    mapeoSalida.reglaId = reglaAplicada.reglaId;
    mapeoSalida.explicacionCorta = reglaAplicada.explicacion;
    mapeoSalida.codigoOrigen = textoOrigenX86(instruccion);
    mapeoSalida.registrosUsados = reunirRegistrosUsados(instruccion);
    mapeoSalida.codigoDestino.clear();
    for (auto& instruccionDestino : secuencia) {
        if (!mapeoSalida.codigoDestino.empty()) {
            mapeoSalida.codigoDestino += "\n";
        }
        mapeoSalida.codigoDestino += instruccionDestino.emitirTexto();
        instruccionDestino.reglaId = reglaAplicada.reglaId;
        instruccionDestino.explicacion = reglaAplicada.explicacion;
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
        resultado.diagnosticos = gestor.obtenerTodos();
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
    return resultado;
}

ResultadoTraduccion Traductor::traducir(const std::string& codigoFuente) {
    std::vector<Instruccion> instrucciones = AnalizadorSintactico::analizarPrograma(codigoFuente);
    return traducirInstrucciones(instrucciones);
}
