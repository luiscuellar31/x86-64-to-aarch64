#ifndef INSTRUCCION_HPP
#define INSTRUCCION_HPP

#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include "diagnostico.hpp"

/**
 * @brief Códigos de operación x86-64 soportados inicialmente.
 */
enum class CodigoOperacion {
    Desconocido,
    Etiqueta, // Representa una definicion de etiqueta pura (ej. "inicio:")
    Mov,
    Add,
    Sub,
    And,
    Or,
    Xor,
    Cmp,
    Jmp,
    Je,
    Jne,
    Jl,
    Jle,
    Jg,
    Jge,
    Push,
    Pop,
    Call,
    Ret
};

/**
 * @brief Convierte un CodigoOperacion a su representación textual mnemónica.
 */
std::string codigoOperacionATexto(CodigoOperacion codigo);

/**
 * @brief Obtiene el CodigoOperacion a partir de una cadena de mnemónico.
 */
CodigoOperacion textoACodigoOperacion(const std::string& texto);

/**
 * @brief Tipos de operandos que puede recibir una instrucción.
 */
enum class TipoOperando {
    Desconocido,
    Registro,
    Inmediato,
    Etiqueta,
    Memoria
};

/**
 * @brief Convierte un TipoOperando a una descripción en texto.
 */
std::string tipoOperandoATexto(TipoOperando tipo);

/**
 * @brief Representa un operando de memoria x86-64 estructurado (ej. [rbp - 8]).
 */
struct OperandoMemoria {
    std::string registroBase;
    int64_t desplazamiento;
    int anchoBits;

    OperandoMemoria();
    OperandoMemoria(const std::string& base, int64_t desplazamientoEnBytes = 0, int anchoEnBits = 64);
    std::string aTexto() const;
};

/**
 * @brief Representa un operando individual dentro de una instrucción x86-64.
 *
 * El significado de cada campo depende de `tipo`:
 *
 *   tipo         valor                          valorNumerico      memoria
 *   -----------  -----------------------------  -----------------  ----------------------------
 *   Registro     nombre en minusculas ("rax")   sin uso            sin uso
 *   Inmediato    literal en minusculas ("0x10") valor del literal  sin uso
 *   Etiqueta     nombre de la etiqueta          sin uso            sin uso
 *   Memoria      texto del acceso ("[rbp - 8]") sin uso            base, desplazamiento y ancho
 *   Desconocido  texto que no se reconocio      sin uso            sin uso
 */
struct Operando {
    TipoOperando tipo;
    std::string valor;
    int64_t valorNumerico;
    OperandoMemoria memoria;

    Operando(TipoOperando tipoOperando, const std::string& valorTexto, int64_t numero = 0);
    Operando(const OperandoMemoria& operandoMemoria);

    bool esRegistro() const;
    bool esInmediato() const;
    bool esEtiqueta() const;
    bool esMemoria() const;

    static Operando crearRegistro(const std::string& nombreRegistro);
    // Devuelve Desconocido si el literal no es decimal/hexadecimal o excede int64_t.
    static Operando crearInmediato(const std::string& valorInmediato);
    static Operando crearEtiqueta(const std::string& nombreEtiqueta);
    static Operando crearMemoria(const std::string& registroBase, int64_t desplazamiento = 0, int anchoBits = 64);

    // Representación textual para depuración o explicaciones didácticas
    std::string aTexto() const;
};

/**
 * @brief Representa una instrucción ensamblador x86-64 completa en memoria.
 */
struct Instruccion {
    CodigoOperacion codigoOperacion;
    std::vector<Operando> operandos;
    int numeroLinea;
    std::string etiqueta; // Nombre de etiqueta asociada o definida en esta linea
    // Mnemonico tal como se escribio, en minusculas. Permite nombrar en el diagnostico una
    // instruccion que codigoOperacion solo registra como Desconocido. Vacio en una etiqueta pura.
    std::string mnemonico;
    std::optional<Diagnostico> errorSintactico; // Primer error de parseo de esta linea

    Instruccion(CodigoOperacion codigo, int linea = 1);
    Instruccion(CodigoOperacion codigo, const std::vector<Operando>& listaOperandos, int linea = 1);

    bool tieneEtiqueta() const;
    bool esEtiquetaPura() const;
    bool esInstruccion(CodigoOperacion codigo) const;
    bool esSalto() const;
    bool esSaltoCondicional() const;
    bool esStack() const;
    bool esLlamada() const;
    size_t cantidadOperandos() const;
    // Comprueba el indice: lanza std::out_of_range si la instruccion no tiene ese operando.
    const Operando& operando(size_t indice) const;

    void agregarOperando(const Operando& operando);
};

#endif // INSTRUCCION_HPP
