#ifndef RECUPERADOR_HPP
#define RECUPERADOR_HPP

#include "base_conocimiento.hpp"
#include <string>
#include <unordered_map>
#include <vector>

/**
 * @brief Fragmento de la base junto con su pertinencia para una pregunta.
 */
struct FragmentoRecuperado {
    Fragmento fragmento;
    double puntuacion; // Mayor cuanto mas pertinente; solo sirve para comparar fragmentos entre si
};

/**
 * @brief Resultado de buscar una pregunta en la base de conocimiento.
 */
struct ResultadoDeBusqueda {
    // De mayor a menor puntuacion. Vacio si ningun termino de la pregunta aparece en la base.
    std::vector<FragmentoRecuperado> fragmentos;
    // Terminos de la pregunta que no aparecen en ningun documento: indicio de que la base no la cubre.
    std::vector<std::string> terminosDesconocidos;
};

/**
 * @brief Terminos de un texto tal como los compara la busqueda.
 *
 * Pasa a minusculas, quita los acentos, separa por todo lo que no sea letra, digito o guion
 * bajo, y descarta las letras sueltas y las palabras vacias del español, como "de" o "que".
 * Asi "¿Qué registros…?" y "que registros" producen los mismos terminos.
 */
std::vector<std::string> extraerTerminos(const std::string& texto);

/**
 * @brief Busca en la base los fragmentos mas pertinentes para una pregunta.
 *
 * Usa coincidencia lexica con la formula BM25: un termino pesa mas cuanto menos fragmentos
 * lo contienen, y un fragmento puntua mas cuantas mas veces lo usa en relacion con su longitud.
 * No usa ningun modelo ni la red: la misma pregunta sobre la misma base da siempre el mismo orden.
 */
class Recuperador {
public:
    explicit Recuperador(const std::vector<Fragmento>& fragmentosDeLaBase);

    ResultadoDeBusqueda buscar(const std::string& pregunta, size_t maximoDeFragmentos) const;

private:
    std::vector<Fragmento> fragmentos;
    // Por cada fragmento, cuantas veces aparece cada termino.
    std::vector<std::unordered_map<std::string, int>> frecuenciasPorFragmento;
    std::vector<double> terminosPorFragmento;
    // Por cada termino, en cuantos fragmentos aparece.
    std::unordered_map<std::string, int> fragmentosQueLoContienen;
    double mediaDeTerminosPorFragmento;

    double puntuar(size_t indiceDeFragmento, const std::vector<std::string>& terminosDeLaPregunta) const;
};

#endif // RECUPERADOR_HPP
