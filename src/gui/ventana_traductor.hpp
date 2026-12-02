#ifndef VENTANA_TRADUCTOR_HPP
#define VENTANA_TRADUCTOR_HPP

#include "resultado_traduccion.hpp"
#include <QString>
#include <QWidget>
#include <filesystem>

class PanelAsistente;
class QLabel;
class QPlainTextEdit;
class QPushButton;

/**
 * @brief Ventana de doble panel: entrada x86-64 a la izquierda y salida AArch64 a la derecha.
 *
 * No contiene reglas de traduccion: muestra el resultado de Traductor::traducir junto con
 * sus explicaciones y diagnosticos. Al mover el cursor por la entrada, resalta las lineas
 * AArch64 que corresponden a la linea x86-64 actual, segun los mapeos del mismo resultado.
 * Al detener el puntero sobre una linea de cualquiera de los dos paneles, un globo explica
 * su traduccion con esos mismos mapeos. Si la traduccion se rechaza, marca las lineas con
 * error y muestra cada diagnostico con su categoria y su sugerencia. El panel del asistente
 * responde preguntas sobre la linea del cursor; la traduccion no depende de el.
 */
class VentanaTraductor : public QWidget {
public:
    /**
     * @param raizDelProyecto Carpeta con la documentacion que consulta el asistente.
     * @param puertoDelAsistente Puerto de 127.0.0.1 donde escucha el servicio del modelo.
     */
    VentanaTraductor(const std::filesystem::path& raizDelProyecto, int puertoDelAsistente,
                     QWidget* padre = nullptr);

    // Devuelven false, tras mostrar el motivo en el panel inferior, si el archivo no pudo usarse.
    bool cargarArchivo(const QString& ruta);
    bool guardarArchivo(const QString& ruta);

    // Texto del globo de una linea, numerada desde 1. Vacio si la linea no tiene traduccion vigente.
    QString globoDeLineaX86(int lineaX86) const;
    QString globoDeLineaAArch64(int lineaAArch64) const;

    // Diagnosticos de una linea de la entrada, con su categoria y sugerencia. Vacio si no tiene.
    QString errorDeLineaX86(int lineaX86) const;

protected:
    // Atiende la peticion de globo de los dos paneles de codigo.
    bool eventFilter(QObject* observado, QEvent* evento) override;

private:
    QPlainTextEdit* entradaX86;
    QPlainTextEdit* salidaAArch64;
    QPlainTextEdit* explicaciones;
    QLabel* detalleDeLinea;
    PanelAsistente* panelAsistente;
    QPushButton* botonTraducir;
    QPushButton* botonLimpiar;
    QPushButton* botonCargar;
    QPushButton* botonGuardar;

    // Ultima traduccion de la entrada actual: con mapeos si se acepto, con diagnosticos si se rechazo.
    ResultadoTraduccion resultadoVigente;
    // Texto de la entrada la ultima vez que cambio, para distinguir una edicion de un cambio de color.
    QString textoDeLaEntrada;

    // Pasos de la construccion de la ventana, en el orden en que se ejecutan.
    void crearEditores();
    void crearBotones();
    void organizarVentana();
    void conectarAcciones();

    void traducir();
    void limpiar();
    void atenderCambioDeLaEntrada();
    // Borra la salida anterior y deshabilita Guardar: ya no corresponde a la entrada actual.
    void invalidarResultado();
    // Resalta la linea x86-64 del cursor y sus lineas AArch64, y muestra la regla aplicada o,
    // si la linea tiene un diagnostico, su error.
    void actualizarCorrespondencia();
    // Texto de la linea de detalle bajo el codigo. El tono es "regla", "error" o "neutro".
    void mostrarDetalleDeLinea(const QString& texto, const char* tono);
    void elegirEntrada();
    void elegirSalida();
    void mostrarErrorArchivo(const QString& mensaje);
};

#endif // VENTANA_TRADUCTOR_HPP
