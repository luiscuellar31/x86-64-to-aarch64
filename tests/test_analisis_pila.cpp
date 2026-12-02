#include <cassert>
#include <iostream>
#include <string>
#include <vector>
#include "traductor.hpp"

static void comprobarAceptado(const std::string& codigo) {
    ResultadoTraduccion resultado = Traductor::traducir(codigo);
    if (!resultado.esExitoso()) {
        std::cout << "Rechazo inesperado de:\n" << codigo << resultado.diagnosticos[0].formatear() << "\n";
    }
    assert(resultado.esExitoso());
}

static void comprobarRechazoDePila(const std::string& codigo, int lineaEsperada) {
    ResultadoTraduccion resultado = Traductor::traducir(codigo);
    if (resultado.esExitoso()) {
        std::cout << "Aceptacion inesperada de:\n" << codigo;
    }
    assert(!resultado.esExitoso());
    assert(resultado.diagnosticos[0].codigo == CodigosDiagnostico::kPilaNoEquivalente);
    assert(resultado.diagnosticos[0].numeroLinea == lineaEsperada);
    assert(resultado.codigoGenerado.empty());
    assert(resultado.irDestino.empty());
    assert(resultado.mapeos.empty());
}

void probarUsosEquivalentes() {
    std::cout << "[Test] Probando usos de la pila con el mismo efecto en ambas arquitecturas...\n";

    // Marco canonico con variables locales.
    comprobarAceptado("push rbp\nmov rbp, rsp\nsub rsp, 32\nmov [rbp - 8], rax\nmov rbx, [rbp - 32]\n"
                      "mov rsp, rbp\npop rbp\nret\n");
    // Locales direccionadas con rsp y liberadas con add.
    comprobarAceptado("sub rsp, 32\nmov [rsp], rax\nmov rbx, [rsp + 24]\nadd rsp, 32\nret\n");
    // Dos reservas seguidas forman un solo espacio.
    comprobarAceptado("sub rsp, 16\nsub rsp, 16\nmov rax, [rsp + 24]\nadd rsp, 16\nadd rsp, 16\nret\n");
    // Guardar y restaurar un registro alrededor de una llamada.
    comprobarAceptado("push rbx\ncall f\npop rbx\nret\nf: ret\n");
    // El valor recien guardado se puede leer en [rsp].
    comprobarAceptado("push rax\nmov rbx, [rsp]\npop rax\nret\n");
    // Registros guardados despues de reservar las locales.
    comprobarAceptado("push rbp\nmov rbp, rsp\nsub rsp, 16\npush rbx\nmov [rbp - 8], rax\npop rbx\n"
                      "mov rsp, rbp\npop rbp\nret\n");
    // `mov rsp, rbp` descarta de una vez las locales y los registros guardados.
    comprobarAceptado("push rbp\nmov rbp, rsp\nsub rsp, 16\npush rbx\npush r12\nmov rsp, rbp\npop rbp\nret\n");
    // [rbp] es el rbp guardado por el prologo.
    comprobarAceptado("push rbp\nmov rbp, rsp\nmov rax, [rbp]\nmov rsp, rbp\npop rbp\nret\n");
    // Dos caminos que se unen con la misma pila.
    comprobarAceptado("push rbx\ncmp rax, 0\nje fin\nmov rbx, 1\nfin: pop rbx\nret\n");
    // Un bucle que usa una variable local.
    comprobarAceptado("push rbp\nmov rbp, rsp\nsub rsp, 16\nmov rcx, 4\nbucle: mov [rbp - 8], rcx\n"
                      "sub rcx, 1\ncmp rcx, 0\njne bucle\nmov rsp, rbp\npop rbp\nret\n");
    // Dos salidas de la misma funcion, cada una con su epilogo.
    comprobarAceptado("push rbp\nmov rbp, rsp\nsub rsp, 16\ncmp rax, 0\nje otra\nmov rsp, rbp\npop rbp\nret\n"
                      "otra: mov rax, [rbp - 8]\nmov rsp, rbp\npop rbp\nret\n");
    // rbp como registro comun, sin usarlo de base.
    comprobarAceptado("mov rbp, 5\nadd rbp, 1\nmov rax, rbp\nret\n");
}

void probarAlineacion() {
    std::cout << "[Test] Probando que rsp solo se mueva en multiplos de 16 (E060)...\n";

    for (const auto& ajuste : {"sub rsp, 8", "sub rsp, 24", "add rsp, 8", "sub rsp, 0", "sub rsp, -16"}) {
        comprobarRechazoDePila(std::string(ajuste) + "\nret\n", 1);
    }
}

void probarAccesosFueraDelEspacioReservado() {
    std::cout << "[Test] Probando rechazo de accesos cuya posicion cambia en AArch64 (E060)...\n";

    // Sin marco, rbp no se sabe a donde apunta.
    comprobarRechazoDePila("mov [rbp - 8], rax\nret\n", 1);
    // Marco sin reserva: la zona bajo la cima no esta protegida en AArch64.
    comprobarRechazoDePila("push rbp\nmov rbp, rsp\nmov [rbp - 8], rax\nmov rsp, rbp\npop rbp\nret\n", 3);
    // Mas alla de lo reservado.
    comprobarRechazoDePila("push rbp\nmov rbp, rsp\nsub rsp, 16\nmov rax, [rbp - 24]\nmov rsp, rbp\npop rbp\nret\n", 4);
    // Un push entre el marco y la reserva desplaza las locales 8 bytes mas en AArch64.
    comprobarRechazoDePila("push rbp\nmov rbp, rsp\npush rbx\nsub rsp, 16\nmov rax, [rbp - 16]\n"
                           "mov rsp, rbp\npop rbp\nret\n", 5);
    // Por encima del marco: direccion de retorno y argumentos en pila.
    comprobarRechazoDePila("push rbp\nmov rbp, rsp\nmov rax, [rbp + 8]\nmov rsp, rbp\npop rbp\nret\n", 3);
    comprobarRechazoDePila("push rbp\nmov rbp, rsp\nmov rax, [rbp + 16]\nmov rsp, rbp\npop rbp\nret\n", 3);
    // Un marco fijado al entrar: [rbp] es la direccion de retorno.
    comprobarRechazoDePila("mov rbp, rsp\nmov rax, [rbp]\nret\n", 2);
    // Tras dos push, el segundo dato esta a 8 bytes en x86-64 y a 16 en AArch64.
    comprobarRechazoDePila("push rax\npush rbx\nmov rcx, [rsp + 8]\npop rbx\npop rax\nret\n", 3);
    // Sin nada propio en la pila, [rsp] es la direccion de retorno.
    comprobarRechazoDePila("mov rax, [rsp]\nret\n", 1);
    // Por debajo de la cima.
    comprobarRechazoDePila("sub rsp, 16\nmov [rsp - 8], rax\nadd rsp, 16\nret\n", 2);
    // Fuera de la reserva de la cima.
    comprobarRechazoDePila("sub rsp, 16\nmov rax, [rsp + 16]\nadd rsp, 16\nret\n", 2);
    // rbp modificado deja de ser el marco.
    comprobarRechazoDePila("push rbp\nmov rbp, rsp\nsub rsp, 16\nadd rbp, 8\nmov rax, [rbp - 8]\nret\n", 5);
    // Una subrutina no puede usar el marco de quien la llama.
    comprobarRechazoDePila("push rbp\nmov rbp, rsp\nsub rsp, 16\ncall f\nmov rsp, rbp\npop rbp\nret\n"
                           "f: mov rax, [rbp - 8]\nret\n", 8);
}

void probarBalance() {
    std::cout << "[Test] Probando rechazo de usos que no dejan la pila igual en AArch64 (E060)...\n";

    // pop sin push: retiraria la direccion de retorno o datos del llamante.
    comprobarRechazoDePila("pop rax\nret\n", 1);
    // pop sobre una reserva: libera 8 bytes en x86-64 y 16 en AArch64.
    comprobarRechazoDePila("sub rsp, 16\npop rax\nret\n", 2);
    // add para descartar dos push: son 16 bytes en x86-64 y 32 en AArch64.
    comprobarRechazoDePila("push rax\npush rbx\nadd rsp, 16\nret\n", 3);
    // add que no coincide con la reserva.
    comprobarRechazoDePila("sub rsp, 32\nadd rsp, 16\nret\n", 2);
    // ret con un registro todavia guardado.
    comprobarRechazoDePila("push rax\nret\n", 2);
    // ret con espacio todavia reservado.
    comprobarRechazoDePila("sub rsp, 16\nret\n", 2);
    // Restablecer el marco sin haberlo fijado.
    comprobarRechazoDePila("push rbx\nmov rsp, rbp\nret\n", 2);
    // Dos caminos que se unen con pilas distintas.
    comprobarRechazoDePila("cmp rax, 0\nje fin\npush rbx\nfin: ret\n", 4);
}

void probarOrdenConElAnalisisDeFlags() {
    std::cout << "[Test] Probando el orden de los diagnosticos de pila y de flags...\n";

    ResultadoTraduccion resultado = Traductor::traducir("pop rax\nadd rax, 1\nje fin\nfin: ret\n");
    assert(resultado.diagnosticos.size() == 2);
    assert(resultado.diagnosticos[0].codigo == CodigosDiagnostico::kPilaNoEquivalente);
    assert(resultado.diagnosticos[0].numeroLinea == 1);
    assert(resultado.diagnosticos[1].codigo == CodigosDiagnostico::kFlagsSinCmp);
    assert(resultado.diagnosticos[1].numeroLinea == 3);
}

int main() {
    std::cout << "=== Pruebas del analisis de equivalencia de la pila ===\n";
    probarUsosEquivalentes();
    probarAlineacion();
    probarAccesosFueraDelEspacioReservado();
    probarBalance();
    probarOrdenConElAnalisisDeFlags();
    std::cout << "Todas las pruebas del analisis de la pila pasaron con exito.\n";
    return 0;
}
