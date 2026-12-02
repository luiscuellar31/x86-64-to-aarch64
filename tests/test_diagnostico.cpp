#include <iostream>
#include <cassert>
#include "diagnostico.hpp"

void probarFormateoDiagnostico() {
    std::cout << "[Test] Probando creacion y formateo de Diagnostico...\n";

    // 1. Error con linea y columna
    Diagnostico diagnosticoConColumna = Diagnostico::crearError(
        CodigosDiagnostico::kInstruccionDesconocida, 4, "instruccion desconocida 'vmovaps'", 5);

    assert(diagnosticoConColumna.severidad == SeveridadDiagnostico::Error);
    assert(diagnosticoConColumna.codigo == "E001");
    assert(diagnosticoConColumna.numeroLinea == 4);
    assert(diagnosticoConColumna.numeroColumna == 5);
    assert(diagnosticoConColumna.formatear() == "linea 4:5: [E001] ERROR: instruccion desconocida 'vmovaps'");

    // 2. Advertencia sin columna
    Diagnostico diagnosticoSinColumna = Diagnostico::crearAdvertencia(
        "W002", 10, "etiqueta declarada pero no utilizada");

    assert(diagnosticoSinColumna.severidad == SeveridadDiagnostico::Advertencia);
    assert(diagnosticoSinColumna.numeroColumna == 0);
    assert(diagnosticoSinColumna.formatear() == "linea 10: [W002] ADVERTENCIA: etiqueta declarada pero no utilizada");

    std::cout << "  -> Exito en formateo de diagnosticos.\n";
}

void probarGestorDiagnosticos() {
    std::cout << "[Test] Probando GestorDiagnosticos...\n";

    GestorDiagnosticos gestor;
    assert(gestor.estaVacio());
    assert(!gestor.tieneErrores());
    assert(gestor.cantidadTotal() == 0);

    // Agregar una advertencia
    gestor.agregarAdvertencia("W001", 1, "directiva ignorada");
    assert(!gestor.tieneErrores());
    assert(gestor.cantidadAdvertencias() == 1);
    assert(gestor.cantidadErrores() == 0);

    // Agregar dos errores
    gestor.agregarError(CodigosDiagnostico::kRegistroNoSoportado64Bit, 2, "registro 'eax' no soportado en modo 64 bits", 5);
    gestor.agregarError(CodigosDiagnostico::kExcesoOperandos, 3, "demasiados operandos para 'add'");

    assert(gestor.tieneErrores());
    assert(gestor.cantidadTotal() == 3);
    assert(gestor.cantidadErrores() == 2);
    assert(gestor.cantidadAdvertencias() == 1);

    // Verificar lista obtenida
    const auto& lista = gestor.obtenerTodos();
    assert(lista.size() == 3);
    assert(lista[1].codigo == "E021");

    // Limpiar
    gestor.limpiar();
    assert(gestor.estaVacio());
    assert(!gestor.tieneErrores());

    std::cout << "  -> Exito en comportamiento de GestorDiagnosticos.\n";
}

void probarAyudaDeDiagnostico() {
    std::cout << "[Test] Probando la categoria y la sugerencia de los diagnosticos...\n";

    // Cada codigo del proyecto tiene una orientacion general.
    for (const auto& codigo : {CodigosDiagnostico::kInstruccionDesconocida,
                               CodigosDiagnostico::kFormaOperandoNoSoportada,
                               CodigosDiagnostico::kRegistroNoSoportado64Bit, CodigosDiagnostico::kExcesoOperandos,
                               CodigosDiagnostico::kFaltanOperandos, CodigosDiagnostico::kInmediatoInvalido,
                               CodigosDiagnostico::kOperandoNoCodificable, CodigosDiagnostico::kSintaxisInvalida,
                               CodigosDiagnostico::kEtiquetaNoDefinida, CodigosDiagnostico::kEtiquetaDuplicada,
                               CodigosDiagnostico::kEtiquetaReservada, CodigosDiagnostico::kFlagsSinCmp,
                               CodigosDiagnostico::kPilaNoEquivalente}) {
        AyudaDeDiagnostico ayuda = ayudaDeDiagnostico(codigo);
        assert(!ayuda.categoria.empty());
        assert(!ayuda.sugerencia.empty());
    }

    // El diagnostico parte de la orientacion de su codigo y la muestra en dos lineas propias.
    Diagnostico duplicada = Diagnostico::crearError(CodigosDiagnostico::kEtiquetaDuplicada, 7,
                                                    "etiqueta 'fin' definida mas de una vez");
    assert(duplicada.ayuda.categoria == "Etiqueta duplicada");
    assert(duplicada.formatearConAyuda() ==
           "linea 7: [E041] ERROR: etiqueta 'fin' definida mas de una vez\n"
           "    categoria: Etiqueta duplicada\n"
           "    sugerencia: use un nombre distinto para cada etiqueta");
    // La primera linea es la de siempre.
    assert(duplicada.formatearConAyuda().rfind(duplicada.formatear(), 0) == 0);

    // Un codigo sin orientacion registrada se muestra en una sola linea.
    Diagnostico sinAyuda = Diagnostico::crearAdvertencia("W002", 10, "etiqueta declarada pero no utilizada");
    assert(sinAyuda.ayuda.categoria.empty() && sinAyuda.ayuda.sugerencia.empty());
    assert(sinAyuda.formatearConAyuda() == sinAyuda.formatear());

    std::cout << "  -> Exito en la orientacion de los diagnosticos.\n";
}

int main() {
    std::cout << "=== Pruebas unitarias de Diagnosticos Estructurados ===\n";
    probarFormateoDiagnostico();
    probarGestorDiagnosticos();
    probarAyudaDeDiagnostico();
    std::cout << "Todas las pruebas de diagnosticos pasaron con exito.\n";
    return 0;
}
