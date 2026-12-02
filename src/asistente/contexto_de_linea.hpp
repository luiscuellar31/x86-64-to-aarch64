#ifndef CONTEXTO_DE_LINEA_HPP
#define CONTEXTO_DE_LINEA_HPP

#include "resultado_traduccion.hpp"
#include <string>

/**
 * @brief Describe en texto lo que el traductor produjo para una linea del programa x86-64.
 *
 * Reune la instruccion de origen, las instrucciones emitidas, la regla aplicada con su
 * explicacion, la correspondencia de registros y los diagnosticos de esa linea. Es el
 * contexto que acompaña a una pregunta sobre una linea concreta: todo sale del resultado
 * de la traduccion, nada se calcula aqui.
 *
 * @return Texto vacio si la linea no tiene traduccion ni diagnosticos.
 */
std::string describirLineaTraducida(const ResultadoTraduccion& resultado, int lineaX86);

#endif // CONTEXTO_DE_LINEA_HPP
