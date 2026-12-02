#ifndef DIAGNOSTICO_HPP
#define DIAGNOSTICO_HPP

#include <string>
#include <vector>

/**
 * @brief Nivel de severidad de un diagnóstico emitido por el sistema.
 */
enum class SeveridadDiagnostico {
    Informacion,
    Advertencia,
    Error
};

/**
 * @brief Convierte la severidad a una cadena representativa.
 */
std::string severidadDiagnosticoATexto(SeveridadDiagnostico severidad);

/**
 * @brief Códigos de error y diagnóstico estándar del proyecto.
 */
namespace CodigosDiagnostico {
    inline const std::string kInstruccionDesconocida = "E001";
    inline const std::string kFormaOperandoNoSoportada = "E014";
    inline const std::string kRegistroNoSoportado64Bit = "E021";
    inline const std::string kExcesoOperandos = "E022";
    inline const std::string kFaltanOperandos = "E023";
    inline const std::string kInmediatoInvalido = "E024";
    inline const std::string kOperandoNoCodificable = "E025";
    inline const std::string kSintaxisInvalida = "E030";
    inline const std::string kEtiquetaNoDefinida = "E040";
    inline const std::string kEtiquetaDuplicada = "E041";
    inline const std::string kEtiquetaReservada = "E042";
    inline const std::string kFlagsSinCmp = "E050";
    inline const std::string kPilaNoEquivalente = "E060";
}

/**
 * @brief Orientación que acompaña a un diagnóstico: a qué clase de problema pertenece y cómo resolverlo.
 */
struct AyudaDeDiagnostico {
    std::string categoria;
    std::string sugerencia;
};

/**
 * @brief Orientación general de un código de diagnóstico. Vacía si el código no tiene ninguna registrada.
 */
AyudaDeDiagnostico ayudaDeDiagnostico(const std::string& codigo);

/**
 * @brief Estructura que describe un diagnóstico de compilación o traducción con ubicación precisa.
 */
struct Diagnostico {
    SeveridadDiagnostico severidad;
    std::string codigo;
    int numeroLinea;
    int numeroColumna;
    std::string mensaje;
    // Parte de la orientación general de su código; quien lo crea puede precisarla.
    AyudaDeDiagnostico ayuda;

    Diagnostico(SeveridadDiagnostico nivel, const std::string& codigoError,
                int linea, const std::string& textoMensaje, int columna = 0);

    // Fábricas convenientes y legibles
    static Diagnostico crearError(const std::string& codigoError, int linea,
                                  const std::string& mensaje, int columna = 0);

    static Diagnostico crearAdvertencia(const std::string& codigoError, int linea,
                                        const std::string& mensaje, int columna = 0);

    // Formatea el diagnóstico en formato estándar (ej. "linea 4:1: [E001] ERROR: mensaje")
    std::string formatear() const;

    // Igual que formatear, seguido de una línea para la categoría y otra para la sugerencia
    std::string formatearConAyuda() const;
};

/**
 * @brief Contenedor y gestor de la lista de diagnósticos generados durante el análisis o traducción.
 */
class GestorDiagnosticos {
private:
    std::vector<Diagnostico> listaDiagnosticos;

public:
    void agregar(const Diagnostico& diagnostico);

    void agregarError(const std::string& codigo, int linea,
                      const std::string& mensaje, int columna = 0);

    void agregarAdvertencia(const std::string& codigo, int linea,
                            const std::string& mensaje, int columna = 0);

    bool tieneErrores() const;
    bool estaVacio() const;
    size_t cantidadTotal() const;
    size_t cantidadErrores() const;
    size_t cantidadAdvertencias() const;

    const std::vector<Diagnostico>& obtenerTodos() const;
    void limpiar();
};

#endif // DIAGNOSTICO_HPP
