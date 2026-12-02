#include <cassert>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
#include "analizador_sintactico.hpp"
#include "codificacion_aarch64.hpp"
#include "traductor.hpp"
#include "validador.hpp"

static const int64_t kMinimo = std::numeric_limits<int64_t>::min();
static const int64_t kMaximo = std::numeric_limits<int64_t>::max();

void probarInmediatosAritmeticos() {
    std::cout << "[Test] Probando los limites del inmediato de add, sub y cmp...\n";

    for (int64_t valor : {0LL, 1LL, 4095LL, -4095LL, 4096LL, -4096LL, 8192LL, 16773120LL, -16773120LL}) {
        assert(esInmediatoAritmetico(valor));
    }
    for (int64_t valor : {4097LL, -4097LL, 5000LL, 16773121LL, 16777216LL}) {
        assert(!esInmediatoAritmetico(valor));
    }
    assert(!esInmediatoAritmetico(kMinimo));
    assert(!esInmediatoAritmetico(kMaximo));
}

void probarInmediatosLogicos() {
    std::cout << "[Test] Probando los inmediatos de and, orr y eor...\n";

    // Un unico bloque contiguo de unos, tal cual o repetido.
    for (int64_t valor : {0x1LL, 0xFLL, 0xFFLL, 0xFF00LL, 0x7FFFLL, 0x5555555555555555LL,
                          0x00FF00FF00FF00FFLL, -2LL, -256LL}) {
        assert(esInmediatoLogico(valor));
    }
    assert(esInmediatoLogico(kMinimo));
    assert(esInmediatoLogico(kMaximo));

    // Ni todos ceros, ni todos unos, ni dos bloques de unos separados.
    for (int64_t valor : {0x0LL, -1LL, 0x5LL, 0x101LL, 0xFF01LL, 0x123LL}) {
        assert(!esInmediatoLogico(valor));
    }
}

void probarInmediatosDeMovimiento() {
    std::cout << "[Test] Probando los inmediatos que caben en un solo mov...\n";

    for (int64_t valor : {0x0LL, -1LL, 42LL, 0xFFFFLL, 0x10000LL, 0xFFFF0000LL, -65536LL,
                          0x5555555555555555LL, 0x1234000000000000LL}) {
        assert(esInmediatoDeMovimiento(valor));
    }
    assert(esInmediatoDeMovimiento(kMinimo));
    assert(esInmediatoDeMovimiento(kMaximo));

    // Dos bloques de 16 bits distintos de cero que tampoco forman un patron logico.
    for (int64_t valor : {0x10001LL, 0x123456789LL, 0x12345678LL}) {
        assert(!esInmediatoDeMovimiento(valor));
    }
}

void probarDesplazamientosDeMemoria() {
    std::cout << "[Test] Probando los desplazamientos de ldr y str...\n";

    for (int64_t desplazamiento : {-256LL, -8LL, -1LL, 0LL, 4LL, 255LL, 256LL, 4096LL, 32760LL}) {
        assert(esDesplazamientoDeMemoria(desplazamiento));
    }
    // Fuera del rango con signo y, ademas, no multiplo de 8 o demasiado grande.
    for (int64_t desplazamiento : {-257LL, -4096LL, 257LL, 260LL, 32761LL, 32768LL}) {
        assert(!esDesplazamientoDeMemoria(desplazamiento));
    }
}

void probarRechazoDeOperandosNoCodificables() {
    std::cout << "[Test] Probando rechazo de operandos no codificables (E025)...\n";

    const std::vector<std::string> casos = {
        "add rax, 5000", "sub rax, 4097", "cmp rax, 5000", "add rsp, 4097",
        "and rax, 0", "or rax, 5", "xor rax, -1",
        "mov rax, 0x123456789",
        "mov rax, [rbp - 257]", "mov [rbp - 264], rax", "mov rax, [rsp + 257]"
    };
    for (const auto& texto : casos) {
        Instruccion instruccion = AnalizadorSintactico::analizarTexto(texto, 4);
        assert(!instruccion.errorSintactico.has_value());
        GestorDiagnosticos gestor;
        assert(!Validador::validarInstruccion(instruccion, gestor));
        assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kOperandoNoCodificable);
        assert(gestor.obtenerTodos()[0].numeroLinea == 4);

        ResultadoTraduccion resultado = Traductor::traducir("; cabecera\n\n\n" + texto + "\nret\n");
        assert(!resultado.esExitoso());
        assert(resultado.codigoGenerado.empty());
        assert(resultado.irDestino.empty());
    }
}

void probarInmediatosQueNoExistenEnX86() {
    std::cout << "[Test] Probando rechazo de inmediatos de mas de 32 bits fuera de mov (E024)...\n";

    for (const auto& texto : {"add rax, 2147483648", "sub rax, -2147483649", "cmp rax, 0x100000000",
                              "and rax, 0x5555555555555555", "or rax, 0xff00000000", "xor rax, 0x80000000"}) {
        GestorDiagnosticos gestor;
        assert(!Validador::validarInstruccion(AnalizadorSintactico::analizarTexto(texto, 2), gestor));
        assert(gestor.obtenerTodos()[0].codigo == CodigosDiagnostico::kInmediatoInvalido);
        assert(gestor.obtenerTodos()[0].numeroLinea == 2);
    }

    // mov si admite 64 bits, y los extremos de 32 bits con signo existen en las demas.
    for (const auto& texto : {"mov rax, 0x5555555555555555", "and rax, -2147483648", "and rax, 2147483647"}) {
        GestorDiagnosticos gestor;
        assert(Validador::validarInstruccion(AnalizadorSintactico::analizarTexto(texto, 2), gestor));
    }
}

void probarAceptacionEnLosLimites() {
    std::cout << "[Test] Probando la emision de operandos en el limite de lo codificable...\n";

    const std::vector<std::string> validas = {
        "mov rax, [rbp - 256]", "mov [rbp + 255], rax", "mov rax, [rsp + 32760]"
    };
    for (const auto& texto : validas) {
        GestorDiagnosticos gestor;
        assert(Validador::validarInstruccion(AnalizadorSintactico::analizarTexto(texto, 1), gestor));
    }

    ResultadoTraduccion resultado = Traductor::traducir(
        "add rax, 4095\n"
        "sub rax, 4096\n"
        "cmp rax, -4095\n"
        "and rax, 0x7fffffff\n"
        "or rax, -2\n"
        "mov rbx, 0xFFFF0000\n"
        "mov rcx, -65536\n"
        "ret\n");
    assert(resultado.esExitoso());
    assert(resultado.codigoGenerado ==
        "    add x0, x0, #4095\n"
        "    sub x0, x0, #4096\n"
        "    cmp x0, #-4095\n"
        "    and x0, x0, #0x7fffffff\n"
        "    orr x0, x0, #-2\n"
        "    mov x19, #0xffff0000\n"
        "    mov x4, #-65536\n"
        "    ret\n");
}

int main() {
    std::cout << "=== Pruebas de los limites de codificacion de AArch64 ===\n";
    probarInmediatosAritmeticos();
    probarInmediatosLogicos();
    probarInmediatosDeMovimiento();
    probarDesplazamientosDeMemoria();
    probarRechazoDeOperandosNoCodificables();
    probarInmediatosQueNoExistenEnX86();
    probarAceptacionEnLosLimites();
    std::cout << "Todas las pruebas de codificacion pasaron con exito.\n";
    return 0;
}
