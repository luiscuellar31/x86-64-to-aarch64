#ifndef EDITOR_CODIGO_HPP
#define EDITOR_CODIGO_HPP

#include <QPlainTextEdit>

class QPaintEvent;
class QSyntaxHighlighter;

// Arquitectura del codigo que muestra un editor. Decide el color de sus instrucciones.
enum class ArquitecturaDelCodigo {
    X86,
    AArch64
};

/**
 * @brief Editor de texto para codigo ensamblador: letra de ancho fijo, numeros de linea y color.
 *
 * Los numeros de linea son los mismos que citan los diagnosticos. El editor distingue por su
 * forma el comentario, la etiqueta y la instruccion; no decide que se acepta ni como se
 * traduce, que es tarea del nucleo.
 */
class EditorDeCodigo : public QPlainTextEdit {
public:
    explicit EditorDeCodigo(ArquitecturaDelCodigo arquitectura, QWidget* padre = nullptr);

    // Ancho de la franja de numeros, segun cuantas cifras tenga la ultima linea.
    int anchoDeLaFranjaDeNumeros() const;
    // Dibuja los numeros de las lineas visibles. Lo invoca la franja cuando debe repintarse.
    void pintarFranjaDeNumeros(QPaintEvent* evento);

protected:
    void resizeEvent(QResizeEvent* evento) override;
    // Al cambiar el tema del sistema, el codigo se vuelve a colorear con los colores nuevos.
    void changeEvent(QEvent* evento) override;

private:
    QWidget* franjaDeNumeros;
    QSyntaxHighlighter* resaltador;

    void ajustarMargenIzquierdo();
    void desplazarFranja(const QRect& zona, int desplazamientoVertical);
};

#endif // EDITOR_CODIGO_HPP
