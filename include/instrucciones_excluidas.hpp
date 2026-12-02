#ifndef INSTRUCCIONES_EXCLUIDAS_HPP
#define INSTRUCCIONES_EXCLUIDAS_HPP

#include "diagnostico.hpp"
#include "instruccion.hpp"

/**
 * @brief Explica por que una instruccion queda fuera del subconjunto soportado.
 *
 * Reconoce las familias de x86-64 que el traductor excluye a proposito (SSE, AVX, x87,
 * saltos sin signo, desplazamientos, directivas) para que el diagnostico diga a cual
 * pertenece la instruccion y que puede hacerse. Un mnemonico que no figura en ninguna
 * familia se informa como desconocido.
 *
 * @param instruccion Instruccion cuyo mnemonico no tiene regla de traduccion.
 * @return Categoria y sugerencia para su diagnostico.
 */
AyudaDeDiagnostico explicarInstruccionExcluida(const Instruccion& instruccion);

#endif // INSTRUCCIONES_EXCLUIDAS_HPP
