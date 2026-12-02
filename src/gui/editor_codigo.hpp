#ifndef EDITOR_CODIGO_HPP
#define EDITOR_CODIGO_HPP

#include <QPlainTextEdit>

class QPaintEvent;
class QSyntaxHighlighter;

/**
 * @brief Editor de texto para codigo ensamblador: letra de ancho fijo, numeros de linea y color.
 *
 * Los numeros de linea son los mismos que citan los diagnosticos. El color distingue por su
 * forma los comentarios, las etiquetas, la instruccion y los numeros; no decide que se acepta
 * ni como se traduce, que es tarea del nucleo.
 */
class EditorDeCodigo : public QPlainTextEdit {
public:
    explicit EditorDeCodigo(QWidget* padre = nullptr);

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
