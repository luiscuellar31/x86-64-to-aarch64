#include <iostream>
#include <cassert>
#include "validador.hpp"
#include "analizador_sintactico.hpp"
#include "traductor.hpp"

void probarCasosValidos() {
    std::cout << "[Test] Probando instrucciones validas...\n";

    GestorDiagnosticos gestor;
    std::vector<Instruccion> validas = {
        AnalizadorSintactico::analizarTexto("mov rax, rbx", 1),
        AnalizadorSintactico::analizarTexto("mov rax, 42", 2),
        AnalizadorSintactico::analizarTexto("add rax, rbx", 3),
        AnalizadorSintactico::analizarTexto("add rax, 5", 4),
        AnalizadorSintactico::analizarTexto("sub rax, 1", 5),
        AnalizadorSintactico::analizarTexto("ret", 6),
        AnalizadorSintactico::analizarTexto("inicio:", 7),
        AnalizadorSintactico::analizarTexto("and rax, rbx", 8),
        AnalizadorSintactico::analizarTexto("and rax, 15", 9),
        AnalizadorSintactico::analizarTexto("or rbx, rcx", 10),
        AnalizadorSintactico::analizarTexto("or rbx, 1", 11),
        AnalizadorSintactico::analizarTexto("xor rax, rax", 12),
        AnalizadorSintactico::analizarTexto("xor rax, 255", 13),
        AnalizadorSintactico::analizarTexto("cmp rax, rbx", 14),
        AnalizadorSintactico::analizarTexto("cmp rax, 0", 15),
        AnalizadorSintactico::analizarTexto("je fin", 16),
        AnalizadorSintactico::analizarTexto("jne fin", 17),
        AnalizadorSintactico::analizarTexto("jl fin", 18),
        AnalizadorSintactico::analizarTexto("jle fin", 19),
        AnalizadorSintactico::analizarTexto("jg fin", 20),
        AnalizadorSintactico::analizarTexto("jge fin", 21),
        AnalizadorSintactico::analizarTexto("jmp fin", 22),
        AnalizadorSintactico::analizarTexto("fin:", 23)
    };

    bool resultado = Validador::validarPrograma(validas, gestor);
    assert(resultado == true);
    assert(!gestor.tieneErrores());
    assert(gestor.cantidadErrores() == 0);

    std::cout << "  -> Exito en casos validos.\n";
}

void probarRegistrosDesconocidos() {
    std::cout << "[Test] Probando rechazo de registros no soportados o de 32 bits (E021)...\n";

    GestorDiagnosticos gestor;
    // 'eax' no es de 64 bits en nuestro subconjunto
    Instruccion instruccionReg32 = AnalizadorSintactico::analizarTexto("mov eax, 10", 1);
    bool resultado = Validador::validarInstruccion(instruccionReg32, gestor);

    assert(resultado == false);
    assert(gestor.tieneErrores());
    assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kRegistroNoSoportado64Bit);

    // Fuente con registro no soportado
    GestorDiagnosticos gestor2;
    Instruccion instruccionFuenteInvalida = AnalizadorSintactico::analizarTexto("add rax, r99", 2);
    assert(Validador::validarInstruccion(instruccionFuenteInvalida, gestor2) == false);

    // cmp con subregistro
    GestorDiagnosticos gestorCmp;
    Instruccion instruccionCmp32 = AnalizadorSintactico::analizarTexto("cmp eax, 0", 3);
    assert(Validador::validarInstruccion(instruccionCmp32, gestorCmp) == false);
    assert(gestorCmp.obtenerTodos()[0].codigo == CodigosDiagnostico::kRegistroNoSoportado64Bit);

    std::cout << "  -> Exito en rechazo de registros desconocidos.\n";
}

void probarOperandosInvertidos() {
    std::cout << "[Test] Probando rechazo de operandos invertidos o de tipo invalido (E014)...\n";

    GestorDiagnosticos gestor;
    // Constante como primer operando (destino inmediato)
    Instruccion instruccionInvertida = AnalizadorSintactico::analizarTexto("mov 42, rax", 3);
    bool resultado = Validador::validarInstruccion(instruccionInvertida, gestor);

    assert(resultado == false);
    assert(gestor.tieneErrores());
    assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // Destino inmediato en operacion logica
    GestorDiagnosticos gestorXor;
    Instruccion instruccionXorInvertida = AnalizadorSintactico::analizarTexto("xor 42, rax", 4);
    assert(Validador::validarInstruccion(instruccionXorInvertida, gestorXor) == false);
    assert(gestorXor.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // Primer operando inmediato en cmp
    GestorDiagnosticos gestorCmp;
    Instruccion instruccionCmpInvertida = AnalizadorSintactico::analizarTexto("cmp 10, rax", 5);
    assert(Validador::validarInstruccion(instruccionCmpInvertida, gestorCmp) == false);
    assert(gestorCmp.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // Salto con operando numerico inmediato en vez de etiqueta
    GestorDiagnosticos gestorJmp;
    Instruccion instruccionJmpImm = AnalizadorSintactico::analizarTexto("jmp 42", 6);
    assert(Validador::validarInstruccion(instruccionJmpImm, gestorJmp) == false);
    assert(gestorJmp.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    std::cout << "  -> Exito en rechazo de operandos invertidos e invalidos.\n";
}

void probarExcesoOperandos() {
    std::cout << "[Test] Probando rechazo de exceso de operandos (E022)...\n";

    // 1. Tres operandos en add
    GestorDiagnosticos gestor1;
    Instruccion instruccionTresOps = AnalizadorSintactico::analizarTexto("add rax, rbx, rcx", 4);
    assert(Validador::validarInstruccion(instruccionTresOps, gestor1) == false);
    assert(gestor1.obtenerTodos()[0].codigo == CodigosDiagnostico::kExcesoOperandos);

    // 2. Operando en ret
    GestorDiagnosticos gestor2;
    Instruccion instruccionRetConOp = AnalizadorSintactico::analizarTexto("ret rax", 5);
    assert(Validador::validarInstruccion(instruccionRetConOp, gestor2) == false);
    assert(gestor2.obtenerTodos()[0].codigo == CodigosDiagnostico::kExcesoOperandos);

    // 3. Tres operandos en cmp
    GestorDiagnosticos gestor3;
    Instruccion instruccionCmpTres = AnalizadorSintactico::analizarTexto("cmp rax, rbx, 5", 6);
    assert(Validador::validarInstruccion(instruccionCmpTres, gestor3) == false);
    assert(gestor3.obtenerTodos()[0].codigo == CodigosDiagnostico::kExcesoOperandos);

    // 4. Dos operandos en jmp
    GestorDiagnosticos gestor4;
    Instruccion instruccionJmpDos = AnalizadorSintactico::analizarTexto("jmp fin, rax", 7);
    assert(Validador::validarInstruccion(instruccionJmpDos, gestor4) == false);
    assert(gestor4.obtenerTodos()[0].codigo == CodigosDiagnostico::kExcesoOperandos);

    std::cout << "  -> Exito en rechazo de exceso de operandos.\n";
}

void probarFaltaOperandos() {
    std::cout << "[Test] Probando rechazo por falta de operandos (E023)...\n";

    GestorDiagnosticos gestor;
    Instruccion instruccionUnOp = AnalizadorSintactico::analizarTexto("mov rax", 6);
    assert(Validador::validarInstruccion(instruccionUnOp, gestor) == false);
    assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kFaltanOperandos);

    // cmp sin segundo operando
    GestorDiagnosticos gestorCmp;
    Instruccion instruccionCmpUno = AnalizadorSintactico::analizarTexto("cmp rax", 7);
    assert(Validador::validarInstruccion(instruccionCmpUno, gestorCmp) == false);
    assert(gestorCmp.obtenerTodos()[0].codigo == CodigosDiagnostico::kFaltanOperandos);

    // jmp sin operando
    GestorDiagnosticos gestorJmp;
    Instruccion instruccionJmpCero = AnalizadorSintactico::analizarTexto("jmp", 8);
    assert(Validador::validarInstruccion(instruccionJmpCero, gestorJmp) == false);
    assert(gestorJmp.obtenerTodos()[0].codigo == CodigosDiagnostico::kFaltanOperandos);

    std::cout << "  -> Exito en rechazo por falta de operandos.\n";
}

void probarInstruccionDesconocida() {
    std::cout << "[Test] Probando rechazo de instruccion desconocida (E001)...\n";

    GestorDiagnosticos gestor;
    Instruccion instruccionDesconocida = AnalizadorSintactico::analizarTexto("vmovaps ymm0, ymm1", 7);
    assert(Validador::validarInstruccion(instruccionDesconocida, gestor) == false);
    assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kInstruccionDesconocida);

    std::cout << "  -> Exito en rechazo de instruccion desconocida.\n";
}

void probarFamiliaDeLaInstruccionExcluida() {
    std::cout << "[Test] Probando que una instruccion excluida informe su familia y una sugerencia...\n";

    struct CasoExcluido {
        std::string texto;
        std::string mnemonico;
        std::string categoria;
    };
    const std::vector<CasoExcluido> casos = {
        {"vmovaps ymm0, ymm1", "vmovaps", "AVX (SIMD)"},
        {"vaddps xmm0, xmm1, xmm2", "vaddps", "AVX (SIMD)"},
        {"movaps xmm0, xmm1", "movaps", "SSE (coma flotante y SIMD)"},
        {"ADDSD XMM0, [rbp]", "addsd", "SSE (coma flotante y SIMD)"},
        {"fld [rbp]", "fld", "x87 (coma flotante)"},
        {"fld1", "fld1", "x87 (coma flotante)"},
        {"ja fin", "ja", "Salto sin signo"},
        {"jz fin", "jz", "Alias de un salto soportado"},
        {"inc rax", "inc", "Aritmetica fuera del subconjunto"},
        {"imul rax, rbx", "imul", "Aritmetica fuera del subconjunto"},
        {"shl rax, 2", "shl", "Desplazamiento o rotacion"},
        {"cmovg rax, rbx", "cmovg", "Movimiento condicional"},
        {"global inicio", "global", "Directiva de ensamblador"},
        {"instruccion_inventada rax", "instruccion_inventada", "Mnemonico desconocido"}
    };
    for (const auto& caso : casos) {
        GestorDiagnosticos gestor;
        Instruccion instruccion = AnalizadorSintactico::analizarTexto(caso.texto, 7);
        assert(instruccion.mnemonico == caso.mnemonico);
        assert(!Validador::validarInstruccion(instruccion, gestor));

        const Diagnostico& diagnostico = gestor.obtenerTodos()[0];
        assert(diagnostico.codigo == CodigosDiagnostico::kInstruccionDesconocida);
        assert(diagnostico.numeroLinea == 7);
        assert(diagnostico.mensaje == "la instruccion '" + caso.mnemonico + "' no pertenece al subconjunto soportado");
        assert(diagnostico.ayuda.categoria == caso.categoria);
        assert(!diagnostico.ayuda.sugerencia.empty());
    }

    // La sugerencia de inc propone la forma soportada.
    GestorDiagnosticos gestorInc;
    Validador::validarInstruccion(AnalizadorSintactico::analizarTexto("inc rax", 1), gestorInc);
    assert(gestorInc.obtenerTodos()[0].ayuda.sugerencia.find("add reg, 1") != std::string::npos);

    // Una instruccion soportada conserva su mnemonico; una etiqueta pura no tiene.
    assert(AnalizadorSintactico::analizarTexto("MOV RBX, RAX", 1).mnemonico == "mov");
    assert(AnalizadorSintactico::analizarTexto("inicio:", 1).mnemonico.empty());

    // Sin mnemonico que nombrar, el diagnostico usa la orientacion general del codigo.
    GestorDiagnosticos gestorSinTexto;
    assert(!Validador::validarInstruccion(Instruccion(CodigoOperacion::Desconocido, 3), gestorSinTexto));
    assert(gestorSinTexto.obtenerTodos()[0].ayuda.categoria == "Instruccion fuera del subconjunto");
}

void probarEtiquetasNoDefinidas() {
    std::cout << "[Test] Probando rechazo de saltos a etiquetas no definidas (E040)...\n";

    GestorDiagnosticos gestor;
    std::vector<Instruccion> programa = {
        AnalizadorSintactico::analizarTexto("inicio:", 1),
        AnalizadorSintactico::analizarTexto("cmp rax, 0", 2),
        AnalizadorSintactico::analizarTexto("je destino_fantasma", 3),
        AnalizadorSintactico::analizarTexto("ret", 4)
    };

    bool resultado = Validador::validarPrograma(programa, gestor);
    assert(resultado == false);
    assert(gestor.tieneErrores());
    assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kEtiquetaNoDefinida);

    std::cout << "  -> Exito en rechazo de salto a etiqueta no definida.\n";
}

void probarMemoriaLocal() {
    std::cout << "[Test] Probando validacion de memoria local controlada...\n";

    // 1. Formas validas de memoria en mov. Que el acceso caiga en espacio reservado
    //    depende del programa completo y lo comprueba el analisis de la pila.
    for (const auto& texto : {"mov rax, [rbp - 8]", "mov [rbp - 16], rbx", "mov rax, [rbp + 16]",
                              "mov rax, [rbp]", "mov [rsp], rax"}) {
        GestorDiagnosticos gestorValido;
        assert(Validador::validarInstruccion(AnalizadorSintactico::analizarTexto(texto, 1), gestorValido));
        assert(!gestorValido.tieneErrores());
    }

    // 2. Rechazo de memoria a memoria
    GestorDiagnosticos gestorMemMem;
    Instruccion instruccionMemMem = AnalizadorSintactico::analizarTexto("mov [rbp - 8], [rbp - 16]", 6);
    assert(Validador::validarInstruccion(instruccionMemMem, gestorMemMem) == false);
    assert(gestorMemMem.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // 3. Rechazo de inmediato a memoria
    GestorDiagnosticos gestorMemImm;
    Instruccion instruccionMemImm = AnalizadorSintactico::analizarTexto("mov [rbp - 8], 42", 7);
    assert(Validador::validarInstruccion(instruccionMemImm, gestorMemImm) == false);
    assert(gestorMemImm.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // 4. Rechazo de registro base de 32 bits (ebp)
    GestorDiagnosticos gestorBase32;
    Instruccion instruccionBase32 = AnalizadorSintactico::analizarTexto("mov rax, [ebp - 8]", 8);
    assert(Validador::validarInstruccion(instruccionBase32, gestorBase32) == false);
    assert(gestorBase32.obtenerTodos()[0].codigo == CodigosDiagnostico::kRegistroNoSoportado64Bit);
    assert(gestorBase32.obtenerTodos()[0].formatear() ==
           "linea 8: [E021] ERROR: registro base 'ebp' no soportado en modo solo 64 bits");

    GestorDiagnosticos gestorDestino32;
    Instruccion destino32 = AnalizadorSintactico::analizarTexto("mov [ebp], 42", 9);
    assert(!Validador::validarInstruccion(destino32, gestorDestino32));
    assert(gestorDestino32.obtenerTodos()[0].formatear() ==
           "linea 9: [E021] ERROR: registro base 'ebp' no soportado en modo solo 64 bits");

    // 5. Rechazo de memoria en operacion aritmetica (add)
    GestorDiagnosticos gestorAddMem;
    Instruccion instruccionAddMem = AnalizadorSintactico::analizarTexto("add rax, [rbp - 8]", 9);
    assert(Validador::validarInstruccion(instruccionAddMem, gestorAddMem) == false);
    assert(gestorAddMem.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // 6. Rechazo de memoria en operacion logica (xor)
    GestorDiagnosticos gestorXorMem;
    Instruccion instruccionXorMem = AnalizadorSintactico::analizarTexto("xor [rbp - 8], rax", 10);
    assert(Validador::validarInstruccion(instruccionXorMem, gestorXorMem) == false);
    assert(gestorXorMem.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // 7. Rechazo de memoria en comparacion (cmp)
    GestorDiagnosticos gestorCmpMem;
    Instruccion instruccionCmpMem = AnalizadorSintactico::analizarTexto("cmp rax, [rbp - 8]", 11);
    assert(Validador::validarInstruccion(instruccionCmpMem, gestorCmpMem) == false);
    assert(gestorCmpMem.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    std::cout << "  -> Exito en validacion de memoria local.\n";
}

void probarInstruccionesStack() {
    std::cout << "[Test] Probando validacion de instrucciones de stack (push, pop)...\n";

    // 1. Casos validos
    GestorDiagnosticos gestorValido;
    std::vector<Instruccion> validas = {
        AnalizadorSintactico::analizarTexto("push rbp", 1),
        AnalizadorSintactico::analizarTexto("push rbx", 2),
        AnalizadorSintactico::analizarTexto("pop rbx", 3),
        AnalizadorSintactico::analizarTexto("pop rbp", 4)
    };
    assert(Validador::validarPrograma(validas, gestorValido) == true);
    assert(!gestorValido.tieneErrores());

    // 2. Falta de operandos
    GestorDiagnosticos gestorFaltaPush, gestorFaltaPop;
    Instruccion instruccionPushVacia = AnalizadorSintactico::analizarTexto("push", 5);
    Instruccion instruccionPopVacia = AnalizadorSintactico::analizarTexto("pop", 6);
    assert(Validador::validarInstruccion(instruccionPushVacia, gestorFaltaPush) == false);
    assert(gestorFaltaPush.obtenerTodos()[0].codigo == CodigosDiagnostico::kFaltanOperandos);
    assert(Validador::validarInstruccion(instruccionPopVacia, gestorFaltaPop) == false);
    assert(gestorFaltaPop.obtenerTodos()[0].codigo == CodigosDiagnostico::kFaltanOperandos);

    // 3. Exceso de operandos
    GestorDiagnosticos gestorExceso;
    Instruccion instruccionExceso = AnalizadorSintactico::analizarTexto("push rax, rbx", 7);
    assert(Validador::validarInstruccion(instruccionExceso, gestorExceso) == false);
    assert(gestorExceso.obtenerTodos()[0].codigo == CodigosDiagnostico::kExcesoOperandos);

    // 4. Inmediato no permitido en este subconjunto
    GestorDiagnosticos gestorImm;
    Instruccion instruccionPushImm = AnalizadorSintactico::analizarTexto("push 42", 8);
    assert(Validador::validarInstruccion(instruccionPushImm, gestorImm) == false);
    assert(gestorImm.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // 5. Subregistros de 32 bits
    GestorDiagnosticos gestor32;
    Instruccion instruccionPush32 = AnalizadorSintactico::analizarTexto("push ebp", 9);
    assert(Validador::validarInstruccion(instruccionPush32, gestor32) == false);
    assert(gestor32.obtenerTodos()[0].codigo == CodigosDiagnostico::kRegistroNoSoportado64Bit);

    // 6. Memoria no permitida en push/pop
    GestorDiagnosticos gestorMem;
    Instruccion instruccionPushMem = AnalizadorSintactico::analizarTexto("push [rbp - 8]", 10);
    assert(Validador::validarInstruccion(instruccionPushMem, gestorMem) == false);
    assert(gestorMem.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    std::cout << "  -> Exito en validacion de push y pop.\n";
}

void probarValidacionLlamadas() {
    std::cout << "[Test] Probando validacion de instruccion call...\n";

    // 1. Caso valido con definicion de subrutina
    GestorDiagnosticos gestorValido;
    std::vector<Instruccion> programa = {
        AnalizadorSintactico::analizarTexto("inicio:", 1),
        AnalizadorSintactico::analizarTexto("call duplicar", 2),
        AnalizadorSintactico::analizarTexto("ret", 3),
        AnalizadorSintactico::analizarTexto("duplicar:", 4),
        AnalizadorSintactico::analizarTexto("ret", 5)
    };
    assert(Validador::validarPrograma(programa, gestorValido) == true);
    assert(!gestorValido.tieneErrores());

    // 2. Falta de operando (call sin destino)
    GestorDiagnosticos gestorFalta;
    Instruccion instruccionCallVacia = AnalizadorSintactico::analizarTexto("call", 6);
    assert(Validador::validarInstruccion(instruccionCallVacia, gestorFalta) == false);
    assert(gestorFalta.obtenerTodos()[0].codigo == CodigosDiagnostico::kFaltanOperandos);

    // 3. Exceso de operandos (call con mas de una etiqueta)
    GestorDiagnosticos gestorExceso;
    Instruccion instruccionCallExceso = AnalizadorSintactico::analizarTexto("call f1, f2", 7);
    assert(Validador::validarInstruccion(instruccionCallExceso, gestorExceso) == false);
    assert(gestorExceso.obtenerTodos()[0].codigo == CodigosDiagnostico::kExcesoOperandos);

    // 4. Operando de llamada no es etiqueta (inmediato o registro indirecto no soportado)
    GestorDiagnosticos gestorImm;
    Instruccion instruccionCallImm = AnalizadorSintactico::analizarTexto("call 42", 8);
    assert(Validador::validarInstruccion(instruccionCallImm, gestorImm) == false);
    assert(gestorImm.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    GestorDiagnosticos gestorReg;
    Instruccion instruccionCallReg = AnalizadorSintactico::analizarTexto("call rax", 9);
    assert(Validador::validarInstruccion(instruccionCallReg, gestorReg) == false);
    assert(gestorReg.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);

    // 5. Etiqueta de llamada no definida en el programa
    GestorDiagnosticos gestorNoDef;
    std::vector<Instruccion> progInexistente = {
        AnalizadorSintactico::analizarTexto("inicio:", 1),
        AnalizadorSintactico::analizarTexto("call subrutina_fantasma", 2),
        AnalizadorSintactico::analizarTexto("ret", 3)
    };
    assert(Validador::validarPrograma(progInexistente, gestorNoDef) == false);
    assert(gestorNoDef.obtenerTodos()[0].codigo == CodigosDiagnostico::kEtiquetaNoDefinida);

    std::cout << "  -> Exito en validacion de call.\n";
}

void probarBasesDeMemoriaFueraDelSubconjunto() {
    const std::vector<std::string> casos = {
        "mov rax, [rax + 8]", "mov [rdi], rax", "mov rax, [r15]"
    };
    for (const auto& texto : casos) {
        Instruccion instruccion = AnalizadorSintactico::analizarTexto(texto, 3);
        assert(!instruccion.errorSintactico.has_value());
        GestorDiagnosticos gestor;
        assert(!Validador::validarInstruccion(instruccion, gestor));
        assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);
        assert(gestor.obtenerTodos()[0].numeroLinea == 3);

        ResultadoTraduccion resultado = Traductor::traducir("; cabecera\n\n" + texto);
        assert(!resultado.esExitoso());
        assert(resultado.codigoGenerado.empty());
        assert(resultado.irDestino.empty());
        assert(resultado.mapeos.empty());
    }
}

void probarUsoDeRspComoDato() {
    const std::vector<std::string> casos = {
        "push rsp", "pop rsp", "PUSH RSP", "mov rsp, 42",
        "mov rsp, [rbp]", "mov [rsp], rsp", "and rsp, rax",
        "or rsp, 1", "xor rsp, rax", "and rax, rsp",
        "or rax, rsp", "xor rax, rsp", "add rax, rsp",
        "sub rbp, rsp", "cmp rdi, rsp",
        // rsp solo se mueve una cantidad constante o se restablece desde rbp.
        "mov rsp, rax", "mov rsp, rsp", "add rsp, rax", "sub rsp, rax"
    };
    for (const auto& texto : casos) {
        Instruccion instruccion = AnalizadorSintactico::analizarTexto(texto, 3);
        assert(!instruccion.errorSintactico.has_value());
        GestorDiagnosticos gestor;
        assert(!Validador::validarInstruccion(instruccion, gestor));
        assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);
        assert(gestor.obtenerTodos()[0].numeroLinea == 3);

        ResultadoTraduccion resultado = Traductor::traducir("; cabecera\n\n" + texto);
        assert(!resultado.esExitoso());
        assert(resultado.codigoGenerado.empty());
        assert(resultado.irDestino.empty());
        assert(resultado.mapeos.empty());
    }
}

void probarAnchoDeMemoriaEnLaBiblioteca() {
    for (int anchoBits : {8, 16, 32, 128}) {
        for (const auto& base : {"rbp", "rsp"}) {
            Operando memoria = Operando::crearMemoria(base, -8, anchoBits);
            Instruccion carga(CodigoOperacion::Mov, {Operando::crearRegistro("rax"), memoria}, 7);
            Instruccion almacenamiento(CodigoOperacion::Mov, {memoria, Operando::crearRegistro("rax")}, 7);
            for (const auto& instruccion : {carga, almacenamiento}) {
                GestorDiagnosticos gestor;
                assert(!Validador::validarInstruccion(instruccion, gestor));
                assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);
                ResultadoTraduccion resultado = Traductor::traducirInstrucciones({instruccion});
                assert(!resultado.esExitoso());
                assert(resultado.codigoGenerado.empty());
                assert(resultado.irDestino.empty());
                assert(resultado.mapeos.empty());
            }
        }
    }

    Instruccion carga(CodigoOperacion::Mov,
        {Operando::crearRegistro("rax"), Operando::crearMemoria("RBP", -8, 64)}, 7);
    GestorDiagnosticos gestor;
    assert(Validador::validarInstruccion(carga, gestor));
}

void probarFormasPermitidasConRsp() {
    const std::vector<std::string> casos = {
        "mov rbp, rsp", "mov rsp, rbp", "mov rax, rsp",
        "add rsp, 16", "sub rsp, 16", "cmp rsp, rax", "cmp rsp, 16",
        "mov rax, [rsp]", "mov [rsp], rax", "mov rax, [rbp + 16]"
    };
    for (const auto& texto : casos) {
        GestorDiagnosticos gestor;
        Instruccion instruccion = AnalizadorSintactico::analizarTexto(texto, 1);
        assert(Validador::validarInstruccion(instruccion, gestor));
        assert(!gestor.tieneErrores());
    }
}

void probarEtiquetasUnicasYOrdenDeDiagnosticos() {
    for (const auto& texto : {"inicio:\nret\ninicio:\nret", "inicio: mov rax, 1\ninicio: ret"}) {
        ResultadoTraduccion resultado = Traductor::traducir(texto);
        assert(!resultado.esExitoso());
        assert(resultado.diagnosticos.size() == 1);
        assert(resultado.diagnosticos[0].codigo == CodigosDiagnostico::kEtiquetaDuplicada);
        assert(resultado.codigoGenerado.empty());
        assert(resultado.irDestino.empty());
        assert(resultado.mapeos.empty());
    }

    ResultadoTraduccion distintos = Traductor::traducir(
        "call Destino\njmp destino\nDestino: ret\ndestino: ret\n");
    assert(distintos.esExitoso());
    ResultadoTraduccion orden = Traductor::traducir("mov eax, 1\ninicio: ret\ninicio: ret");
    assert(orden.diagnosticos.size() == 2);
    assert(orden.diagnosticos[0].codigo == CodigosDiagnostico::kRegistroNoSoportado64Bit);
    assert(orden.diagnosticos[0].numeroLinea == 1);
    assert(orden.diagnosticos[1].codigo == CodigosDiagnostico::kEtiquetaDuplicada);
    assert(orden.diagnosticos[1].numeroLinea == 3);
}

void probarSubregistrosEnLasFormasSoportadas() {
    const std::vector<std::string> subregistros = {"eax", "ax", "al", "ah", "r8d", "r8w", "r8b"};
    for (const auto& mnemonico : {"mov", "add", "sub", "and", "or", "xor", "cmp"}) {
        for (const auto& subregistro : subregistros) {
            for (const auto& texto : {
                    std::string(mnemonico) + " " + subregistro + ", 1",
                    std::string(mnemonico) + " rax, " + subregistro}) {
                GestorDiagnosticos gestor;
                Instruccion instruccion = AnalizadorSintactico::analizarTexto(texto, 5);
                assert(!instruccion.errorSintactico.has_value());
                assert(!Validador::validarInstruccion(instruccion, gestor));
                assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kRegistroNoSoportado64Bit);
                assert(gestor.obtenerTodos()[0].numeroLinea == 5);
            }
        }
    }
}

void probarOperandosQueNoSonDatos() {
    std::cout << "[Test] Probando rechazo de etiquetas usadas como operando de datos (E014)...\n";

    const std::vector<std::string> casos = {
        "push fin", "pop fin", "mov rax, fin", "mov fin, rax",
        "add fin, 1", "add rax, fin", "cmp rax, fin"
    };
    for (const auto& texto : casos) {
        Instruccion instruccion = AnalizadorSintactico::analizarTexto(texto, 3);
        assert(!instruccion.errorSintactico.has_value());
        GestorDiagnosticos gestor;
        assert(!Validador::validarInstruccion(instruccion, gestor));
        assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kFormaOperandoNoSoportada);
        assert(gestor.obtenerTodos()[0].numeroLinea == 3);
    }
}

void probarExcesoDeOperandosEnMov() {
    std::cout << "[Test] Probando rechazo de mov con tres operandos (E022)...\n";

    GestorDiagnosticos gestor;
    Instruccion instruccion = AnalizadorSintactico::analizarTexto("mov rax, rbx, rcx", 4);
    assert(!Validador::validarInstruccion(instruccion, gestor));
    assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kExcesoOperandos);
    assert(gestor.obtenerTodos()[0].numeroLinea == 4);
}

void probarBaseDeMemoriaQueNoEsRegistro() {
    std::cout << "[Test] Probando rechazo de bases de memoria que no son registros (E021)...\n";

    for (const auto& texto : {"mov rax, [foo - 8]", "mov [foo], rax"}) {
        Instruccion instruccion = AnalizadorSintactico::analizarTexto(texto, 6);
        assert(!instruccion.errorSintactico.has_value());
        GestorDiagnosticos gestor;
        assert(!Validador::validarInstruccion(instruccion, gestor));
        assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kRegistroNoSoportado64Bit);
        assert(gestor.obtenerTodos()[0].numeroLinea == 6);
    }
}

void probarEtiquetasConNombreDeRegistroAArch64() {
    std::cout << "[Test] Probando rechazo de etiquetas con nombre de registro AArch64 (E042)...\n";

    for (const auto& nombre : {"x0", "X0", "x31", "w30", "lr", "LR", "fp", "xzr", "v0", "q31", "b5", "nzcv"}) {
        for (const auto& definicion : {std::string(nombre) + ":\nret\n", std::string(nombre) + ": ret\n"}) {
            ResultadoTraduccion resultado = Traductor::traducir("jmp " + std::string(nombre) + "\n" + definicion);
            assert(!resultado.esExitoso());
            assert(resultado.diagnosticos.size() == 1);
            assert(resultado.diagnosticos[0].codigo == CodigosDiagnostico::kEtiquetaReservada);
            assert(resultado.diagnosticos[0].numeroLinea == 2);
            assert(resultado.codigoGenerado.empty());
        }
    }

    // Nombres parecidos que el ensamblador si acepta como etiqueta.
    for (const auto& nombre : {"x32", "x01", "x", "ip0", "z0", "registro_x0"}) {
        ResultadoTraduccion resultado = Traductor::traducir("jmp " + std::string(nombre) + "\n" + nombre + ": ret\n");
        assert(resultado.esExitoso());
    }
}

static void comprobarSaltoSinCmp(const std::string& codigo, int lineaEsperada) {
    ResultadoTraduccion resultado = Traductor::traducir(codigo);
    assert(!resultado.esExitoso());
    assert(resultado.diagnosticos.size() == 1);
    assert(resultado.diagnosticos[0].codigo == CodigosDiagnostico::kFlagsSinCmp);
    assert(resultado.diagnosticos[0].numeroLinea == lineaEsperada);
    assert(resultado.codigoGenerado.empty());
    assert(resultado.irDestino.empty());
}

void probarSaltosQueConsultanUnCmp() {
    std::cout << "[Test] Probando saltos condicionales cuyas flags vienen de un cmp...\n";

    const std::vector<std::string> validos = {
        // mov, push y pop no modifican las flags en ninguna de las dos arquitecturas.
        "cmp rax, 0\nmov rbx, 1\npush rbx\npop rbx\nje fin\nfin: ret\n",
        // Varios saltos seguidos consultan el mismo cmp.
        "cmp rax, rbx\nje fin\njl fin\njg fin\nfin: ret\n",
        // El salto hacia atras del bucle llega a un cmp antes de volver a saltar.
        "mov rcx, 4\nbucle: add rax, 1\nsub rcx, 1\ncmp rcx, 0\njne bucle\nret\n",
        // Dos caminos se unen en una etiqueta y ambos traen flags de un cmp.
        "cmp rax, 0\nje otro\ncmp rbx, 0\notro: jl fin\nfin: ret\n",
        // La aritmetica previa no importa si hay un cmp despues.
        "add rax, 1\ncmp rax, 5\njge fin\nfin: ret\n"
    };
    for (const auto& codigo : validos) {
        ResultadoTraduccion resultado = Traductor::traducir(codigo);
        assert(resultado.esExitoso());
    }
}

void probarSaltosSinCmp() {
    std::cout << "[Test] Probando rechazo de saltos que no consultan un cmp (E050)...\n";

    // Cada operacion que modifica las flags en x86-64 pero no en la salida AArch64.
    for (const auto& operacion : {"add rax, 1", "sub rax, 1", "and rax, 1", "or rax, 1", "xor rax, rax"}) {
        comprobarSaltoSinCmp(std::string(operacion) + "\nje fin\nfin: ret\n", 2);
    }
    for (const auto& salto : {"je", "jne", "jl", "jle", "jg", "jge"}) {
        comprobarSaltoSinCmp("sub rcx, 1\n" + std::string(salto) + " fin\nfin: ret\n", 2);
    }

    // Ninguna instruccion establece las flags antes del salto.
    comprobarSaltoSinCmp("je fin\nfin: ret\n", 1);
    // La aritmetica entre el cmp y el salto reemplaza las flags en x86-64.
    comprobarSaltoSinCmp("cmp rax, 0\nadd rax, 1\nje fin\nfin: ret\n", 3);
    // La subrutina puede dejar las flags en cualquier estado.
    comprobarSaltoSinCmp("cmp rax, 0\ncall f\nje fin\nfin: ret\nf: ret\n", 3);
    // Una subrutina no puede depender de las flags de quien la llama.
    comprobarSaltoSinCmp("cmp rax, 0\ncall f\nret\nf: je fin\nfin: ret\n", 4);
    // Basta un camino sin cmp: el que entra por 'otro' llega con las flags de add.
    comprobarSaltoSinCmp("cmp rax, 0\njmp comun\notro: add rax, 1\ncomun: je fin\nfin: ret\n", 4);
    // El bucle tipico de x86-64 que decide con las flags de sub.
    comprobarSaltoSinCmp("mov rcx, 3\nbucle:\nsub rcx, 1\njne bucle\nret\n", 4);

    // jmp no consulta flags: sigue siendo valido despues de aritmetica.
    assert(Traductor::traducir("sub rax, 1\njmp fin\nfin: ret\n").esExitoso());
}

int main() {
    std::cout << "=== Pruebas del Validador Semantico ===\n";
    probarCasosValidos();
    probarRegistrosDesconocidos();
    probarOperandosInvertidos();
    probarExcesoOperandos();
    probarFaltaOperandos();
    probarInstruccionDesconocida();
    probarFamiliaDeLaInstruccionExcluida();
    probarEtiquetasNoDefinidas();
    probarMemoriaLocal();
    probarInstruccionesStack();
    probarValidacionLlamadas();
    probarBasesDeMemoriaFueraDelSubconjunto();
    probarUsoDeRspComoDato();
    probarAnchoDeMemoriaEnLaBiblioteca();
    probarFormasPermitidasConRsp();
    probarEtiquetasUnicasYOrdenDeDiagnosticos();
    probarSubregistrosEnLasFormasSoportadas();
    probarEtiquetasConNombreDeRegistroAArch64();
    probarSaltosQueConsultanUnCmp();
    probarSaltosSinCmp();
    probarOperandosQueNoSonDatos();
    probarExcesoDeOperandosEnMov();
    probarBaseDeMemoriaQueNoEsRegistro();
    std::cout << "Todas las pruebas del validador pasaron con exito.\n";
    return 0;
}
