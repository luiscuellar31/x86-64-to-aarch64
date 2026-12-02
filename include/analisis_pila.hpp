#ifndef ANALISIS_PILA_HPP
#define ANALISIS_PILA_HPP

#include "diagnostico.hpp"
#include "instruccion.hpp"
#include <vector>

/**
 * @brief Comprueba que el uso de la pila tenga el mismo efecto en x86-64 y en AArch64.
 *
 * La traduccion cambia la distribucion de la pila: cada push ocupa 16 bytes en AArch64
 * y 8 en x86-64, y cada call guarda el enlace en otro bloque de 16. Un programa que
 * dependa de las posiciones de x86-64 leeria datos distintos una vez traducido.
 *
 * El analisis simula la pila de cada funcion por todos los caminos de ejecucion:
 * - cada pop debe retirar un registro guardado con push;
 * - `add rsp, N` solo libera la reserva hecha con `sub rsp, N`;
 * - los caminos que se unen deben llegar con la misma pila, y ret con la pila vacia;
 * - un acceso a memoria solo es valido dentro del espacio reservado, cuya posicion
 *   es la misma en ambas arquitecturas.
 *
 * @param instrucciones Programa cuyas instrucciones ya son validas individualmente.
 * @param gestor Gestor donde se acumulan los diagnosticos.
 * @return true si todo el uso de la pila es equivalente.
 */
bool validarUsoDeLaPila(const std::vector<Instruccion>& instrucciones, GestorDiagnosticos& gestor);

#endif // ANALISIS_PILA_HPP
