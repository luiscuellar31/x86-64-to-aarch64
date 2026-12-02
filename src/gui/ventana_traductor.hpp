#ifndef VENTANA_TRADUCTOR_HPP
#define VENTANA_TRADUCTOR_HPP

#include "resultado_traduccion.hpp"
#include <QString>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QPushButton;

/**
 * @brief Ventana de doble panel: entrada x86-64 a la izquierda y salida AArch64 a la derecha.
 *
 * No contiene reglas de traduccion: muestra el resultado de Traductor::traducir junto con
 * sus explicaciones y diagnosticos. Al mover el cursor por la entrada, resalta las lineas
 * AArch64 que corresponden a la linea x86-64 actual, segun los mapeos del mismo resultado.
 */
class VentanaTraductor : public QWidget {
public:
    explicit VentanaTraductor(QWidget* padre = nullptr);

    // Devuelven false, tras mostrar el motivo en el panel inferior, si el archivo no pudo usarse.
    bool cargarArchivo(const QString& ruta);
    bool guardarArchivo(const QString& ruta);

private:
    QPlainTextEdit* entradaX86;
    QPlainTextEdit* salidaAArch64;
    QPlainTextEdit* explicaciones;
    QLabel* detalleDeLinea;
    QPushButton* botonTraducir;
    QPushButton* botonLimpiar;
    QPushButton* botonCargar;
    QPushButton* botonGuardar;

    // Traduccion que se muestra en este momento; sin mapeos mientras no haya una vigente.
    ResultadoTraduccion resultadoVigente;

    // Pasos de la construccion de la ventana, en el orden en que se ejecutan.
    void crearEditores();
    void crearBotones();
    void organizarVentana();
    void conectarAcciones();

    void traducir();
    void limpiar();
    // Borra la salida anterior y deshabilita Guardar: ya no corresponde a la entrada actual.
    void invalidarResultado();
    // Resalta la linea x86-64 del cursor y sus lineas AArch64, y muestra la regla aplicada.
    void actualizarCorrespondencia();
    void elegirEntrada();
    void elegirSalida();
    void mostrarErrorArchivo(const QString& mensaje);
};

#endif // VENTANA_TRADUCTOR_HPP
