#include "analisis_flags.hpp"
#include "flujo_control.hpp"

// De donde vienen las flags al llegar a una instruccion, considerando todos los caminos.
enum class OrigenFlags {
    SinAnalizar, // ningun camino conocido llega a la instruccion
    DeCmp,       // por todos los caminos, la ultima instruccion que las modifico fue un cmp
    NoDeCmp      // por algun camino vienen de otra instruccion, o no se sabe de donde
};

static OrigenFlags flagsAlSalir(const Instruccion& instruccion, OrigenFlags flagsAlEntrar) {
    switch (instruccion.codigoOperacion) {
        case CodigoOperacion::Cmp:
            return OrigenFlags::DeCmp;
        // x86-64 las modifica, pero la instruccion AArch64 emitida no.
        case CodigoOperacion::Add:
        case CodigoOperacion::Sub:
        case CodigoOperacion::And:
        case CodigoOperacion::Or:
        case CodigoOperacion::Xor:
            return OrigenFlags::NoDeCmp;
        // La subrutina puede dejarlas en cualquier estado.
        case CodigoOperacion::Call:
            return OrigenFlags::NoDeCmp;
        // mov, push, pop y los saltos no las tocan en ninguna de las dos arquitecturas.
        default:
            return flagsAlEntrar;
    }
}

bool validarFlagsDeSaltos(const std::vector<Instruccion>& instrucciones, GestorDiagnosticos& gestor) {
    std::unordered_map<std::string, size_t> posicionDeEtiqueta = indexarEtiquetas(instrucciones);
    std::vector<OrigenFlags> flagsAlEntrar(instrucciones.size(), OrigenFlags::SinAnalizar);
    std::vector<size_t> pendientes;

    // Al empezar una funcion no se conoce quien dejo las flags.
    for (size_t entrada : puntosDeEntrada(instrucciones, posicionDeEtiqueta)) {
        flagsAlEntrar[entrada] = OrigenFlags::NoDeCmp;
        pendientes.push_back(entrada);
    }

    while (!pendientes.empty()) {
        size_t posicion = pendientes.back();
        pendientes.pop_back();
        OrigenFlags alSalir = flagsAlSalir(instrucciones[posicion], flagsAlEntrar[posicion]);

        for (size_t sucesor : sucesoresDe(instrucciones, posicion, posicionDeEtiqueta)) {
            // Basta un camino sin cmp para que las flags dejen de ser confiables en el sucesor.
            bool esPrimeraLlegada = flagsAlEntrar[sucesor] == OrigenFlags::SinAnalizar;
            bool pierdeLaGarantia = flagsAlEntrar[sucesor] == OrigenFlags::DeCmp &&
                                    alSalir == OrigenFlags::NoDeCmp;
            if (esPrimeraLlegada || pierdeLaGarantia) {
                flagsAlEntrar[sucesor] = alSalir;
                pendientes.push_back(sucesor);
            }
        }
    }

    bool todosValidos = true;
    for (size_t posicion = 0; posicion < instrucciones.size(); ++posicion) {
        const Instruccion& instruccion = instrucciones[posicion];
        if (instruccion.esSaltoCondicional() && flagsAlEntrar[posicion] == OrigenFlags::NoDeCmp) {
            std::string mnemonico = codigoOperacionATexto(instruccion.codigoOperacion);
            gestor.agregarError(CodigosDiagnostico::kFlagsSinCmp, instruccion.numeroLinea,
                                "el salto '" + mnemonico + "' no consulta las flags de un cmp por todos los caminos; "
                                "en AArch64 add, sub, and, or y xor no las actualizan");
            todosValidos = false;
        }
    }
    return todosValidos;
}
