#ifndef CODIFICACION_AARCH64_HPP
#define CODIFICACION_AARCH64_HPP

#include <cstdint>

/**
 * @brief Limites de codificacion de los operandos en las instrucciones AArch64 que se emiten.
 *
 * Toda instruccion AArch64 ocupa 32 bits, asi que solo le caben ciertos inmediatos y
 * desplazamientos. Un valor fuera de esos limites es correcto en x86-64, pero la
 * instruccion AArch64 de la regla de traduccion no puede representarlo.
 */

// mov xD, #valor: un bloque de 16 bits en cualquier posicion (o su complemento),
// o un inmediato logico.
bool esInmediatoDeMovimiento(int64_t valor);

// add y sub xD, xD, #valor, y cmp xD, #valor: 12 bits sin signo, opcionalmente desplazados
// 12 posiciones. Un valor negativo es valido porque el ensamblador emite la operacion opuesta.
bool esInmediatoAritmetico(int64_t valor);

// and, orr y eor xD, xD, #valor: un patron de bits repetido que contiene un unico bloque
// contiguo de unos. Ni 0 ni -1 son representables.
bool esInmediatoLogico(int64_t valor);

// ldr y str xD, [base, #desplazamiento]: de -256 a 255, o un multiplo de 8 entre 0 y 32760.
bool esDesplazamientoDeMemoria(int64_t desplazamiento);

#endif // CODIFICACION_AARCH64_HPP
