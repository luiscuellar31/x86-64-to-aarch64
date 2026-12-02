#ifndef ANALISIS_FLAGS_HPP
#define ANALISIS_FLAGS_HPP

#include "diagnostico.hpp"
#include "instruccion.hpp"
#include <vector>

/**
 * @brief Comprueba que cada salto condicional consulte flags producidas por un cmp.
 *
 * En x86-64, add, sub, and, or y xor modifican las flags. Las instrucciones AArch64 que se
 * emiten para ellas no lo hacen, asi que un salto que dependiera de esas flags leeria en
 * AArch64 un valor distinto. Solo cmp deja flags equivalentes en ambas arquitecturas.
 *
 * Un salto condicional es valido si, por todos los caminos que llegan a el, la ultima
 * instruccion que modifico las flags fue un cmp.
 *
 * @param instrucciones Programa cuyas instrucciones ya son validas individualmente.
 * @param gestor Gestor donde se acumulan los diagnosticos.
 * @return true si todos los saltos condicionales son validos.
 */
bool validarFlagsDeSaltos(const std::vector<Instruccion>& instrucciones, GestorDiagnosticos& gestor);

#endif // ANALISIS_FLAGS_HPP
