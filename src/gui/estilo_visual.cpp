#include "estilo_visual.hpp"
#include <QApplication>
#include <QFrame>
#include <QLabel>
#include <QPalette>
#include <QProxyStyle>
#include <QStyleHints>

// Fusion dibuja igual en todos los sistemas y respeta la paleta y la hoja de estilo. Se le quita
// el subrayado de la letra de atajo de botones y titulos: los atajos siguen funcionando donde el
// sistema los admite.
class EstiloDeLaAplicacion : public QProxyStyle {
public:
    EstiloDeLaAplicacion() : QProxyStyle("Fusion") {}

    int styleHint(StyleHint pista, const QStyleOption* opcion, const QWidget* widget,
                  QStyleHintReturn* datosDeRetorno) const override {
        if (pista == QStyle::SH_UnderlineShortcut) {
            return 0;
        }
        return QProxyStyle::styleHint(pista, opcion, widget, datosDeRetorno);
    }
};

static ColoresDeLaInterfaz coloresDelTemaClaro() {
    ColoresDeLaInterfaz colores;
    colores.fondo = QColor("#FFFFFF");
    colores.linea = QColor("#E2E2E2");
    colores.texto = QColor("#222222");
    colores.textoSecundario = QColor("#737373");
    colores.seleccion = QColor("#CFE2FF");
    colores.correspondencia = QColor("#FFF0B3");
    colores.error = QColor("#C0392B");
    colores.codigoInstruccion = QColor("#0B5CAD");
    colores.codigoComentario = QColor("#8E8E8E");
    return colores;
}

static ColoresDeLaInterfaz coloresDelTemaOscuro() {
    ColoresDeLaInterfaz colores;
    colores.fondo = QColor("#1E1E1E");
    colores.linea = QColor("#3A3A3A");
    colores.texto = QColor("#E6E6E6");
    colores.textoSecundario = QColor("#9A9A9A");
    colores.seleccion = QColor("#2F4F78");
    colores.correspondencia = QColor("#4A4222");
    colores.error = QColor("#F0817A");
    colores.codigoInstruccion = QColor("#7DB3F2");
    colores.codigoComentario = QColor("#7C7C7C");
    return colores;
}

ColoresDeLaInterfaz coloresDeLaInterfaz() {
    if (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark) {
        return coloresDelTemaOscuro();
    }
    return coloresDelTemaClaro();
}

// El mismo color con otra opacidad, en la forma que entiende una hoja de estilo.
static QString conOpacidad(const QColor& color, int opacidadSobre255) {
    return QString("rgba(%1, %2, %3, %4)")
        .arg(color.red()).arg(color.green()).arg(color.blue()).arg(opacidadSobre255);
}

static QPalette componerPaleta(const ColoresDeLaInterfaz& colores) {
    QPalette paleta;
    paleta.setColor(QPalette::Window, colores.fondo);
    paleta.setColor(QPalette::WindowText, colores.texto);
    paleta.setColor(QPalette::Base, colores.fondo);
    paleta.setColor(QPalette::Text, colores.texto);
    paleta.setColor(QPalette::PlaceholderText, colores.textoSecundario);
    paleta.setColor(QPalette::Button, colores.fondo);
    paleta.setColor(QPalette::ButtonText, colores.texto);
    // El texto seleccionado conserva su color: solo cambia el fondo.
    paleta.setColor(QPalette::Highlight, colores.seleccion);
    paleta.setColor(QPalette::HighlightedText, colores.texto);
    paleta.setColor(QPalette::ToolTipBase, colores.fondo);
    paleta.setColor(QPalette::ToolTipText, colores.texto);
    paleta.setColor(QPalette::Mid, colores.linea);
    paleta.setColor(QPalette::Disabled, QPalette::ButtonText, colores.textoSecundario);
    paleta.setColor(QPalette::Disabled, QPalette::Text, colores.textoSecundario);
    paleta.setColor(QPalette::Disabled, QPalette::WindowText, colores.textoSecundario);
    return paleta;
}

// La hoja de estilo define las formas: lineas finas, botones planos y espacios. Los colores del
// texto y del fondo vienen de la paleta.
static QString componerHojaDeEstilo(const ColoresDeLaInterfaz& colores) {
    QString hoja = R"(
        QLabel { background: transparent; border: none; }
        QLabel[tituloDeZona="true"] { font-weight: 600; }
        QLabel[secundario="true"] { color: @textoSecundario; font-size: 12px; }
        QLabel#detalleDeLinea { color: @textoSecundario; }
        QLabel#detalleDeLinea[tono="regla"], QLabel#detalleDeLinea[tono="error"] { color: @texto; }

        QFrame[divisor="true"] { background: @linea; border: none; max-height: 1px; min-height: 1px; }

        QPlainTextEdit { background: transparent; border: none; }

        QLineEdit {
            background: @fondo;
            border: 1px solid @linea;
            border-radius: 6px;
            padding: 6px 8px;
        }
        QLineEdit:focus { border: 1px solid @textoSecundario; }

        QPushButton {
            background: transparent;
            border: 1px solid @linea;
            border-radius: 6px;
            padding: 5px 12px;
        }
        QPushButton:hover { background: @relleno; }
        QPushButton:pressed { background: @linea; }
        QPushButton:focus { border: 1px solid @textoSecundario; }
        QPushButton:disabled { color: @textoSecundario; }
        QPushButton[principal="true"] {
            background: @texto;
            border: 1px solid @texto;
            color: @fondo;
        }
        QPushButton[principal="true"]:hover { background: @textoSecundario; border: 1px solid @textoSecundario; }
        QPushButton[principal="true"]:pressed { background: @textoSecundario; }
        QPushButton[principal="true"]:disabled {
            background: @linea;
            border: 1px solid @linea;
            color: @textoSecundario;
        }

        QCheckBox { spacing: 8px; }
        QCheckBox::indicator {
            width: 12px;
            height: 12px;
            border: 1px solid @textoSecundario;
            border-radius: 3px;
            background: @fondo;
        }
        QCheckBox::indicator:checked {
            width: 8px;
            height: 8px;
            border: 3px solid @fondo;
            background: @texto;
        }

        QSplitter::handle { background: @linea; }
        QSplitter::handle:horizontal { width: 1px; }
        QSplitter::handle:vertical { height: 1px; }

        QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
        QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
        QScrollBar::handle { background: @linea; border-radius: 3px; }
        QScrollBar::handle:vertical { min-height: 28px; }
        QScrollBar::handle:horizontal { min-width: 28px; }
        QScrollBar::handle:hover { background: @textoSecundario; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

        QToolTip {
            background: @fondo;
            color: @texto;
            border: 1px solid @linea;
            padding: 6px;
        }
    )";

    hoja.replace("@fondo", colores.fondo.name());
    hoja.replace("@linea", colores.linea.name());
    hoja.replace("@textoSecundario", colores.textoSecundario.name());
    hoja.replace("@texto", colores.texto.name());
    // Relleno tenue de un boton bajo el puntero.
    hoja.replace("@relleno", conOpacidad(colores.textoSecundario, 28));
    return hoja;
}

static void aplicarTemaVigente(QApplication& aplicacion) {
    ColoresDeLaInterfaz colores = coloresDeLaInterfaz();
    aplicacion.setPalette(componerPaleta(colores));
    aplicacion.setStyleSheet(componerHojaDeEstilo(colores));
}

void aplicarEstiloVisual(QApplication& aplicacion) {
    aplicacion.setStyle(new EstiloDeLaAplicacion);
    aplicarTemaVigente(aplicacion);
    QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, &aplicacion,
                     [&aplicacion]() { aplicarTemaVigente(aplicacion); });
}

QLabel* crearTituloDeZona(const QString& titulo, QWidget* controlAsociado, QWidget* padre) {
    auto* etiqueta = new QLabel(titulo, padre);
    etiqueta->setProperty("tituloDeZona", true);
    etiqueta->setBuddy(controlAsociado);
    return etiqueta;
}

QLabel* crearTextoSecundario(const QString& texto, QWidget* padre) {
    auto* etiqueta = new QLabel(texto, padre);
    etiqueta->setProperty("secundario", true);
    etiqueta->setWordWrap(true);
    return etiqueta;
}

QFrame* crearLineaDivisoria(QWidget* padre) {
    auto* linea = new QFrame(padre);
    linea->setProperty("divisor", true);
    return linea;
}
