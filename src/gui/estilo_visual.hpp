#ifndef ESTILO_VISUAL_HPP
#define ESTILO_VISUAL_HPP

#include <QColor>
#include <QString>

class QApplication;
class QFrame;
class QLabel;
class QWidget;

/**
 * @brief Colores de la interfaz para el tema vigente, claro u oscuro.
 *
 * Es la unica definicion de los colores: de aqui salen la paleta de la aplicacion, la hoja de
 * estilo, el color del codigo y los resaltados de los editores.
 */
struct ColoresDeLaInterfaz {
    QColor fondo;            // Detras de las tarjetas
    QColor superficie;       // Tarjetas, editores y botones
    QColor superficieSuave;  // Campos de texto y zonas secundarias dentro de una tarjeta
    QColor borde;
    QColor texto;
    QColor textoSecundario;  // Leyendas, estados y textos de ayuda
    QColor acento;           // Accion principal, seleccion y correspondencia entre lineas
    QColor textoSobreAcento;
    QColor error;            // Lineas con diagnostico

    // Colores del codigo ensamblador.
    QColor codigoInstruccion;
    QColor codigoEtiqueta;
    QColor codigoNumero;
    QColor codigoComentario;
};

/**
 * @brief Colores que corresponden al tema del sistema en este momento.
 */
ColoresDeLaInterfaz coloresDeLaInterfaz();

/**
 * @brief Da a toda la aplicacion el mismo aspecto en cualquier sistema.
 *
 * Fija el estilo de dibujo, la paleta y la hoja de estilo, y los renueva si el sistema cambia
 * entre el tema claro y el oscuro mientras la ventana esta abierta.
 */
void aplicarEstiloVisual(QApplication& aplicacion);

// Piezas con las que la ventana y el panel del asistente componen sus zonas.

// Marco redondeado sobre el fondo de la ventana que agrupa una zona.
QFrame* crearTarjeta(QWidget* padre);
// Titulo de una tarjeta. Admite un atajo con "&", que se asocia al control que se le indique.
QLabel* crearTituloDeTarjeta(const QString& titulo, QWidget* controlAsociado, QWidget* padre);
// Texto de ayuda o de estado, mas tenue que el texto principal.
QLabel* crearTextoSecundario(const QString& texto, QWidget* padre);

#endif // ESTILO_VISUAL_HPP
