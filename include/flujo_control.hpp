#ifndef FLUJO_CONTROL_HPP
#define FLUJO_CONTROL_HPP

#include "instruccion.hpp"
#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief Consultas sobre el orden en que pueden ejecutarse las instrucciones de un programa.
 *
 * Las usan los analisis que siguen un estado (las flags, la pila) por todos los caminos de
 * ejecucion. Todas requieren un programa cuyas instrucciones ya pasaron la validacion
 * individual y cuyos saltos y llamadas apuntan a etiquetas definidas.
 */

// Posicion, dentro del programa, de la instruccion que define cada etiqueta.
std::unordered_map<std::string, size_t> indexarEtiquetas(const std::vector<Instruccion>& instrucciones);

// Posiciones de las instrucciones que pueden ejecutarse inmediatamente despues de la indicada.
// Una llamada continua en la instruccion siguiente: la subrutina se analiza como entrada propia.
std::vector<size_t> sucesoresDe(const std::vector<Instruccion>& instrucciones, size_t posicion,
                                const std::unordered_map<std::string, size_t>& posicionDeEtiqueta);

// Posiciones donde la ejecucion puede empezar sin venir de la instruccion anterior ni de un salto:
// el inicio del programa, los destinos de call y las etiquetas que nada mas alcanza.
std::vector<size_t> puntosDeEntrada(const std::vector<Instruccion>& instrucciones,
                                    const std::unordered_map<std::string, size_t>& posicionDeEtiqueta);

#endif // FLUJO_CONTROL_HPP
