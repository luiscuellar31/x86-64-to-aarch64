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
 * estilo, el color del codigo y los resaltados de los editores. La interfaz es neutra y el
 * color tiene un solo significado: azul es x86-64 y verde es AArch64.
 */
struct ColoresDeLaInterfaz {
    QColor fondo;
    QColor linea;            // Lineas divisorias y bordes de botones y campos
    QColor texto;            // Tambien es el relleno del boton principal
    QColor textoSecundario;  // Estados, textos de ayuda y numeros de linea
    QColor relleno;          // Fondo tenue: la pregunta enviada al asistente y un boton bajo el puntero
    QColor seleccion;        // Fondo del texto seleccionado
    QColor error;            // Lineas con diagnostico y codigo de su error

    // Un color por arquitectura: el punto junto al titulo y las instrucciones de su codigo.
    QColor x86;
    QColor aarch64;
    // Fondo de la linea del cursor en el codigo x86-64, y de las lineas AArch64 que le corresponden.
    QColor marcaX86;
    QColor marcaAArch64;

    // Los comentarios del codigo. Lo demas usa el color del texto.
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
// Punto del color de una arquitectura, para acompañar al titulo de su codigo.
QLabel* crearPuntoDeX86(QWidget* padre);
QLabel* crearPuntoDeAArch64(QWidget* padre);

#endif // ESTILO_VISUAL_HPP
