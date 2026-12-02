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
 * estilo, el color del codigo y los resaltados de los editores. La interfaz es neutra: el
 * color se reserva para lo que informa de algo.
 */
struct ColoresDeLaInterfaz {
    QColor fondo;
    QColor linea;            // Lineas divisorias y bordes de botones y campos
    QColor texto;            // Tambien es el relleno del boton principal
    QColor textoSecundario;  // Estados, textos de ayuda y numeros de linea
    QColor seleccion;        // Fondo del texto seleccionado
    QColor correspondencia;  // Marca de la linea del cursor y de las lineas que le corresponden
    QColor error;            // Lineas con diagnostico y texto de su error

    // Colores del codigo ensamblador. El resto del codigo usa el color del texto.
    QColor codigoInstruccion;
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

// Titulo de una zona. Admite un atajo con "&", que se asocia al control que se le indique.
QLabel* crearTituloDeZona(const QString& titulo, QWidget* controlAsociado, QWidget* padre);
// Texto de ayuda o de estado, mas tenue que el texto principal.
QLabel* crearTextoSecundario(const QString& texto, QWidget* padre);
// Linea fina horizontal que separa dos zonas.
QFrame* crearLineaDivisoria(QWidget* padre);

#endif // ESTILO_VISUAL_HPP
