#include "analisis_pila.hpp"
#include "flujo_control.hpp"
#include "tabla_registros.hpp"
#include <optional>

// Un bloque que la funcion en curso puso en la pila.
struct BloqueDePila {
    // true: espacio reservado con `sub rsp, N`, del mismo tamaño en ambas arquitecturas.
    // false: registro guardado con push, de 8 bytes en x86-64 y 16 en AArch64.
    bool esReserva;
    int64_t bytesReservados; // 0 en un registro guardado
};

// Lo que la funcion en curso lleva puesto en la pila al llegar a una instruccion.
struct EstadoDePila {
    std::vector<BloqueDePila> bloques; // del mas antiguo al mas reciente, que es la cima

    // rbp sirve como marco: guarda la posicion de la cima que habia al ejecutar `mov rbp, rsp`.
    bool hayMarco = false;
    size_t bloquesAlFijarElMarco = 0;
};

static bool sonIguales(const EstadoDePila& primero, const EstadoDePila& segundo) {
    if (primero.hayMarco != segundo.hayMarco || primero.bloques.size() != segundo.bloques.size()) {
        return false;
    }
    if (primero.hayMarco && primero.bloquesAlFijarElMarco != segundo.bloquesAlFijarElMarco) {
        return false;
    }
    for (size_t indice = 0; indice < primero.bloques.size(); ++indice) {
        if (primero.bloques[indice].esReserva != segundo.bloques[indice].esReserva ||
            primero.bloques[indice].bytesReservados != segundo.bloques[indice].bytesReservados) {
            return false;
        }
    }
    return true;
}

static bool esElRegistro(const Operando& operando, const std::string& nombre) {
    return operando.esRegistro() && normalizarNombreRegistro(operando.valor) == nombre;
}

// Bytes reservados justo debajo del marco: las reservas hechas inmediatamente despues de `mov rbp, rsp`.
static int64_t bytesReservadosBajoElMarco(const EstadoDePila& estado) {
    int64_t bytes = 0;
    for (size_t indice = estado.bloquesAlFijarElMarco; indice < estado.bloques.size(); ++indice) {
        if (!estado.bloques[indice].esReserva) {
            break;
        }
        bytes += estado.bloques[indice].bytesReservados;
    }
    return bytes;
}

// Bytes reservados en la cima: las ultimas reservas, sin ningun push despues.
static int64_t bytesReservadosEnLaCima(const EstadoDePila& estado) {
    int64_t bytes = 0;
    for (size_t indice = estado.bloques.size(); indice > 0; --indice) {
        if (!estado.bloques[indice - 1].esReserva) {
            break;
        }
        bytes += estado.bloques[indice - 1].bytesReservados;
    }
    return bytes;
}

// Las funciones siguientes devuelven el motivo del rechazo, o una cadena vacia si no lo hay.

static std::string revisarAccesoConRbp(const OperandoMemoria& memoria, const EstadoDePila& estado) {
    if (!estado.hayMarco) {
        return "el acceso " + memoria.aTexto() + " necesita un marco establecido antes con 'mov rbp, rsp'";
    }
    if (memoria.desplazamiento > 0) {
        return "el acceso " + memoria.aTexto() + " queda por encima del marco: ahi estan la direccion de "
               "retorno y los datos del llamante, que cambian de posicion en AArch64";
    }
    if (memoria.desplazamiento == 0) {
        // [rbp] es el ultimo bloque puesto antes de fijar el marco; sin ninguno, es la direccion de retorno.
        if (estado.bloquesAlFijarElMarco == 0) {
            return "el acceso [rbp] apunta a la direccion de retorno, que AArch64 guarda en x30 y no en la pila";
        }
        return "";
    }

    int64_t distanciaBajoElMarco = -memoria.desplazamiento;
    int64_t bytesReservados = bytesReservadosBajoElMarco(estado);
    if (distanciaBajoElMarco < 8 || distanciaBajoElMarco > bytesReservados) {
        return "el acceso " + memoria.aTexto() + " queda fuera de los " + std::to_string(bytesReservados) +
               " bytes reservados con 'sub rsp' justo despues de 'mov rbp, rsp'";
    }
    return "";
}

static std::string revisarAccesoConRsp(const OperandoMemoria& memoria, const EstadoDePila& estado) {
    if (memoria.desplazamiento < 0) {
        return "el acceso " + memoria.aTexto() + " queda por debajo de la cima de la pila, fuera del espacio reservado";
    }
    if (estado.bloques.empty()) {
        return "el acceso " + memoria.aTexto() + " apunta a la direccion de retorno o a datos del llamante, "
               "que cambian de posicion en AArch64";
    }
    if (!estado.bloques.back().esReserva) {
        // Sobre un registro guardado solo coincide la posicion del propio valor.
        if (memoria.desplazamiento != 0) {
            return "el acceso " + memoria.aTexto() + " cruza un registro guardado con push, que ocupa "
                   "8 bytes en x86-64 y 16 en AArch64";
        }
        return "";
    }

    int64_t bytesReservados = bytesReservadosEnLaCima(estado);
    if (memoria.desplazamiento + 8 > bytesReservados) {
        return "el acceso " + memoria.aTexto() + " queda fuera de los " + std::to_string(bytesReservados) +
               " bytes reservados con 'sub rsp' en la cima de la pila";
    }
    return "";
}

static std::string revisarAccesosAMemoria(const Instruccion& instruccion, const EstadoDePila& estado) {
    for (size_t indice = 0; indice < instruccion.cantidadOperandos(); ++indice) {
        const Operando& operando = instruccion.operando(indice);
        if (!operando.esMemoria()) {
            continue;
        }

        std::string motivo;
        if (normalizarNombreRegistro(operando.memoria.registroBase) == "rbp") {
            motivo = revisarAccesoConRbp(operando.memoria, estado);
        } else {
            motivo = revisarAccesoConRsp(operando.memoria, estado);
        }
        if (!motivo.empty()) {
            return motivo;
        }
    }
    return "";
}

static std::string aplicarPop(const Instruccion& instruccion, EstadoDePila& estado) {
    if (estado.bloques.empty()) {
        return "pop sin un push previo en la misma funcion: retiraria datos del llamante";
    }
    if (estado.bloques.back().esReserva) {
        return "pop retiraria espacio reservado con 'sub rsp': en AArch64 libera 16 bytes y en x86-64 solo 8";
    }
    estado.bloques.pop_back();

    // rbp recibe un valor guardado antes: deja de apuntar al marco de esta funcion.
    if (esElRegistro(instruccion.operando(0), "rbp")) {
        estado.hayMarco = false;
    }
    return "";
}

// `sub rsp, N` reserva y `add rsp, N` libera. El validador ya comprobo que N es un inmediato multiplo de 16.
static std::string aplicarAjusteDeRsp(const Instruccion& instruccion, EstadoDePila& estado) {
    int64_t bytes = instruccion.operando(1).valorNumerico;
    if (instruccion.esInstruccion(CodigoOperacion::Sub)) {
        estado.bloques.push_back({true, bytes});
        return "";
    }

    bool liberaLaUltimaReserva = !estado.bloques.empty() && estado.bloques.back().esReserva &&
                                 estado.bloques.back().bytesReservados == bytes;
    if (!liberaLaUltimaReserva) {
        return "'add rsp, " + std::to_string(bytes) + "' solo puede liberar la ultima reserva hecha con "
               "'sub rsp, " + std::to_string(bytes) + "': no sirve para descartar registros guardados con push";
    }
    estado.bloques.pop_back();
    return "";
}

static std::string aplicarMovimiento(const Instruccion& instruccion, EstadoDePila& estado) {
    const Operando& destino = instruccion.operando(0);
    const Operando& fuente = instruccion.operando(1);

    if (esElRegistro(destino, "rbp")) {
        // Solo `mov rbp, rsp` convierte a rbp en marco; cualquier otro valor lo deja como registro comun.
        estado.hayMarco = esElRegistro(fuente, "rsp");
        estado.bloquesAlFijarElMarco = estado.bloques.size();
        return "";
    }

    if (esElRegistro(destino, "rsp")) {
        // El validador solo admite `mov rsp, rbp`, que descarta todo lo puesto despues de fijar el marco.
        if (!estado.hayMarco) {
            return "'mov rsp, rbp' necesita un marco establecido antes con 'mov rbp, rsp'";
        }
        if (estado.bloquesAlFijarElMarco > estado.bloques.size()) {
            return "'mov rsp, rbp' devolveria a la pila bloques que ya se retiraron";
        }
        estado.bloques.resize(estado.bloquesAlFijarElMarco);
    }
    return "";
}

// Aplica el efecto de la instruccion sobre la pila simulada.
static std::string aplicarInstruccion(const Instruccion& instruccion, EstadoDePila& estado) {
    std::string motivo = revisarAccesosAMemoria(instruccion, estado);
    if (!motivo.empty()) {
        return motivo;
    }

    switch (instruccion.codigoOperacion) {
        case CodigoOperacion::Push:
            estado.bloques.push_back({false, 0});
            return "";
        case CodigoOperacion::Pop:
            return aplicarPop(instruccion, estado);
        case CodigoOperacion::Mov:
            return aplicarMovimiento(instruccion, estado);
        case CodigoOperacion::Add:
        case CodigoOperacion::Sub:
            if (esElRegistro(instruccion.operando(0), "rsp")) {
                return aplicarAjusteDeRsp(instruccion, estado);
            }
            break;
        case CodigoOperacion::Ret:
            if (!estado.bloques.empty()) {
                return "ret con la pila sin restablecer: quedan " + std::to_string(estado.bloques.size()) +
                       " bloques puestos por la funcion";
            }
            return "";
        default:
            break;
    }

    // La aritmetica y la logica sobre rbp lo dejan como registro comun.
    bool modificaElDestino = instruccion.esInstruccion(CodigoOperacion::Add) ||
                             instruccion.esInstruccion(CodigoOperacion::Sub) ||
                             instruccion.esInstruccion(CodigoOperacion::And) ||
                             instruccion.esInstruccion(CodigoOperacion::Or) ||
                             instruccion.esInstruccion(CodigoOperacion::Xor);
    if (modificaElDestino && esElRegistro(instruccion.operando(0), "rbp")) {
        estado.hayMarco = false;
    }
    return "";
}

struct CaminoPendiente {
    size_t posicion;
    EstadoDePila estado;
};

bool validarUsoDeLaPila(const std::vector<Instruccion>& instrucciones, GestorDiagnosticos& gestor) {
    std::unordered_map<std::string, size_t> posicionDeEtiqueta = indexarEtiquetas(instrucciones);
    std::vector<std::optional<EstadoDePila>> estadoAlEntrar(instrucciones.size());
    std::vector<std::string> motivoDeRechazo(instrucciones.size());

    // Cada funcion empieza sin haber puesto nada en la pila y sin marco propio.
    std::vector<CaminoPendiente> pendientes;
    for (size_t entrada : puntosDeEntrada(instrucciones, posicionDeEtiqueta)) {
        pendientes.push_back({entrada, EstadoDePila()});
    }

    while (!pendientes.empty()) {
        CaminoPendiente camino = pendientes.back();
        pendientes.pop_back();
        size_t posicion = camino.posicion;

        if (estadoAlEntrar[posicion].has_value()) {
            // Otro camino ya paso por aqui: ambos deben traer la misma pila.
            if (!sonIguales(*estadoAlEntrar[posicion], camino.estado) && motivoDeRechazo[posicion].empty()) {
                motivoDeRechazo[posicion] = "la pila llega a esta instruccion con un contenido distinto segun el camino seguido";
            }
            continue;
        }
        estadoAlEntrar[posicion] = camino.estado;

        EstadoDePila estadoAlSalir = camino.estado;
        std::string motivo = aplicarInstruccion(instrucciones[posicion], estadoAlSalir);
        if (!motivo.empty()) {
            // Sin un estado fiable no se sigue por este camino; el programa ya queda rechazado.
            motivoDeRechazo[posicion] = motivo;
            continue;
        }

        for (size_t sucesor : sucesoresDe(instrucciones, posicion, posicionDeEtiqueta)) {
            pendientes.push_back({sucesor, estadoAlSalir});
        }
    }

    bool todoValido = true;
    for (size_t posicion = 0; posicion < instrucciones.size(); ++posicion) {
        if (!motivoDeRechazo[posicion].empty()) {
            gestor.agregarError(CodigosDiagnostico::kPilaNoEquivalente, instrucciones[posicion].numeroLinea,
                                motivoDeRechazo[posicion]);
            todoValido = false;
        }
    }
    return todoValido;
}
