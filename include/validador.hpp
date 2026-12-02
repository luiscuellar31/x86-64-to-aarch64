#ifndef VALIDADOR_HPP
#define VALIDADOR_HPP

#include "instruccion.hpp"
#include "diagnostico.hpp"
#include <vector>

/**
 * @brief Módulo de validación semántica del subconjunto entero de 64 bits de x86-64.
 *
 * Responsabilidades:
 * - Comprobar que el código de operación esté soportado.
 * - Validar la cantidad y forma de los operandos según cada instrucción.
 * - Verificar registros y accesos a memoria local de 64 bits con base rbp/rsp.
 * - Rechazar inmediatos y desplazamientos que la instrucción AArch64 emitida no puede codificar.
 * - Rechazar usos de rsp que las reglas de emisión actuales no representan.
 * - Comprobar que las etiquetas referenciadas existan y no se definan más de una vez.
 * - Rechazar etiquetas cuyo nombre el ensamblador AArch64 leería como un registro.
 * - Exigir que cada salto condicional consulte flags producidas por un cmp.
 * - Exigir un uso de la pila con el mismo efecto en ambas arquitecturas.
 * - Reportar diagnósticos estructurados con códigos y números de línea.
 */
namespace Validador {
    /**
     * @brief Valida una instrucción individual contra las reglas del subconjunto.
     * @param instruccion Instrucción a validar.
     * @param gestor Gestor donde se acumulan los diagnósticos.
     * @return true si la instrucción es válida, false si contiene errores semánticos.
     */
    bool validarInstruccion(const Instruccion& instruccion, GestorDiagnosticos& gestor);

    /**
     * @brief Valida un programa completo representado como lista de instrucciones.
     * @param instrucciones Vector de instrucciones.
     * @param gestor Gestor donde se acumulan los diagnósticos.
     * @return true si todo el programa es válido, false si existen errores.
     */
    bool validarPrograma(const std::vector<Instruccion>& instrucciones, GestorDiagnosticos& gestor);
}

#endif // VALIDADOR_HPP
