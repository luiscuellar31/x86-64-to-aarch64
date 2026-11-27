#ifndef VENTANA_TRADUCTOR_HPP
#define VENTANA_TRADUCTOR_HPP

#include <QString>
#include <QWidget>

class QPlainTextEdit;
class QPushButton;

/**
 * @brief Ventana de doble panel: entrada x86-64 a la izquierda y salida AArch64 a la derecha.
 *
 * No contiene reglas de traduccion: muestra el resultado de Traductor::traducir junto con
 * sus explicaciones y diagnosticos.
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
    QPushButton* botonTraducir;
    QPushButton* botonLimpiar;
    QPushButton* botonCargar;
    QPushButton* botonGuardar;

    // Pasos de la construccion de la ventana, en el orden en que se ejecutan.
    void crearEditores();
    void crearBotones();
    void organizarVentana();
    void conectarAcciones();

    void traducir();
    void limpiar();
    // Borra la salida anterior y deshabilita Guardar: ya no corresponde a la entrada actual.
    void invalidarResultado();
    void elegirEntrada();
    void elegirSalida();
    void mostrarErrorArchivo(const QString& mensaje);
};

#endif // VENTANA_TRADUCTOR_HPP
