#include "editor_codigo.hpp"
#include "estilo_visual.hpp"
#include <QFontDatabase>
#include <QPainter>
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextBlock>

static const int kEspacioDeLaFranja = 10;

// Franja a la izquierda del editor. El dibujo lo hace el editor, que conoce sus lineas visibles.
class FranjaDeNumeros : public QWidget {
public:
    explicit FranjaDeNumeros(EditorDeCodigo* editor) : QWidget(editor), editor(editor) {}

protected:
    void paintEvent(QPaintEvent* evento) override {
        editor->pintarFranjaDeNumeros(evento);
    }

private:
    EditorDeCodigo* editor;
};

// Distingue en cada linea, por su forma, el comentario, la etiqueta y la instruccion.
class ResaltadorDeEnsamblador : public QSyntaxHighlighter {
public:
    ResaltadorDeEnsamblador(QTextDocument* documento, ArquitecturaDelCodigo arquitectura)
        : QSyntaxHighlighter(documento), arquitectura(arquitectura) {}

private:
    ArquitecturaDelCodigo arquitectura;

protected:
    void highlightBlock(const QString& linea) override {
        ColoresDeLaInterfaz colores = coloresDeLaInterfaz();

        // El comentario va desde el punto y coma hasta el final de la linea.
        qsizetype inicioDelComentario = linea.indexOf(';');
        QString codigo = linea;
        if (inicioDelComentario >= 0) {
            codigo = linea.left(inicioDelComentario);
            setFormat(static_cast<int>(inicioDelComentario), static_cast<int>(linea.size() - inicioDelComentario),
                      colores.codigoComentario);
        }

        // Una etiqueta es un nombre seguido de dos puntos al principio de la linea. Se destaca
        // con el grosor de la letra, no con un color.
        static const QRegularExpression formaDeEtiqueta("^\\s*([A-Za-z_.][A-Za-z0-9_.]*)\\s*:");
        QRegularExpressionMatch etiqueta = formaDeEtiqueta.match(codigo);
        qsizetype finDeLaEtiqueta = 0;
        if (etiqueta.hasMatch()) {
            finDeLaEtiqueta = etiqueta.capturedEnd(0);
            QTextCharFormat formatoDeEtiqueta;
            formatoDeEtiqueta.setFontWeight(QFont::DemiBold);
            setFormat(static_cast<int>(etiqueta.capturedStart(1)), static_cast<int>(etiqueta.capturedLength(1)),
                      formatoDeEtiqueta);
        }

        // La instruccion es la primera palabra que sigue a la etiqueta, si la hay. Lleva el
        // color de su arquitectura.
        static const QRegularExpression formaDeInstruccion("[A-Za-z_.][A-Za-z0-9_.]*");
        QRegularExpressionMatch instruccion = formaDeInstruccion.match(codigo, finDeLaEtiqueta);
        if (instruccion.hasMatch()) {
            QColor colorDeLaInstruccion = colores.x86;
            if (arquitectura == ArquitecturaDelCodigo::AArch64) {
                colorDeLaInstruccion = colores.aarch64;
            }
            setFormat(static_cast<int>(instruccion.capturedStart(0)), static_cast<int>(instruccion.capturedLength(0)),
                      colorDeLaInstruccion);
        }
    }
};

EditorDeCodigo::EditorDeCodigo(ArquitecturaDelCodigo arquitectura, QWidget* padre) : QPlainTextEdit(padre) {
    QFont letraDeCodigo = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    letraDeCodigo.setPointSize(13);
    setFont(letraDeCodigo);
    setLineWrapMode(QPlainTextEdit::NoWrap);

    franjaDeNumeros = new FranjaDeNumeros(this);
    resaltador = new ResaltadorDeEnsamblador(document(), arquitectura);

    connect(this, &QPlainTextEdit::blockCountChanged, this, &EditorDeCodigo::ajustarMargenIzquierdo);
    connect(this, &QPlainTextEdit::updateRequest, this, &EditorDeCodigo::desplazarFranja);
    ajustarMargenIzquierdo();
}

int EditorDeCodigo::anchoDeLaFranjaDeNumeros() const {
    int cifras = 1;
    int lineas = blockCount();
    while (lineas >= 10) {
        lineas /= 10;
        cifras++;
    }
    // Al menos dos cifras, para que el margen no salte al pasar de 9 a 10 lineas.
    if (cifras < 2) {
        cifras = 2;
    }
    return 2 * kEspacioDeLaFranja + fontMetrics().horizontalAdvance(QLatin1Char('9')) * cifras;
}

void EditorDeCodigo::ajustarMargenIzquierdo() {
    setViewportMargins(anchoDeLaFranjaDeNumeros(), 0, 0, 0);
}

void EditorDeCodigo::desplazarFranja(const QRect& zona, int desplazamientoVertical) {
    if (desplazamientoVertical != 0) {
        franjaDeNumeros->scroll(0, desplazamientoVertical);
    } else {
        franjaDeNumeros->update(0, zona.y(), franjaDeNumeros->width(), zona.height());
    }
}

void EditorDeCodigo::resizeEvent(QResizeEvent* evento) {
    QPlainTextEdit::resizeEvent(evento);
    QRect interior = contentsRect();
    franjaDeNumeros->setGeometry(interior.left(), interior.top(), anchoDeLaFranjaDeNumeros(), interior.height());
}

void EditorDeCodigo::changeEvent(QEvent* evento) {
    QPlainTextEdit::changeEvent(evento);
    if (evento->type() == QEvent::PaletteChange && resaltador != nullptr) {
        resaltador->rehighlight();
    }
}

void EditorDeCodigo::pintarFranjaDeNumeros(QPaintEvent* evento) {
    QPainter pintor(franjaDeNumeros);
    pintor.setFont(font());
    pintor.setPen(coloresDeLaInterfaz().textoSecundario);

    QTextBlock bloque = firstVisibleBlock();
    int numeroDeLinea = bloque.blockNumber() + 1;
    qreal bordeSuperior = blockBoundingGeometry(bloque).translated(contentOffset()).top();
    qreal bordeInferior = bordeSuperior + blockBoundingRect(bloque).height();

    while (bloque.isValid() && bordeSuperior <= evento->rect().bottom()) {
        if (bloque.isVisible() && bordeInferior >= evento->rect().top()) {
            QRectF zonaDelNumero(0, bordeSuperior, franjaDeNumeros->width() - kEspacioDeLaFranja,
                                 fontMetrics().height());
            pintor.drawText(zonaDelNumero, Qt::AlignRight | Qt::AlignVCenter, QString::number(numeroDeLinea));
        }
        bloque = bloque.next();
        bordeSuperior = bordeInferior;
        bordeInferior = bordeSuperior + blockBoundingRect(bloque).height();
        numeroDeLinea++;
    }
}
