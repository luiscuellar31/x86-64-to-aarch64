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
    colores.relleno = QColor("#F0F0F0");
    colores.seleccion = QColor("#CFE2FF");
    colores.error = QColor("#C0392B");
    colores.x86 = QColor("#1F6FEB");
    colores.aarch64 = QColor("#1A7F4B");
    colores.marcaX86 = QColor("#DCEBFF");
    colores.marcaAArch64 = QColor("#D6F0E0");
    colores.codigoComentario = QColor("#8E8E8E");
    return colores;
}

static ColoresDeLaInterfaz coloresDelTemaOscuro() {
    ColoresDeLaInterfaz colores;
    colores.fondo = QColor("#1E1E1E");
    colores.linea = QColor("#3A3A3A");
    colores.texto = QColor("#E6E6E6");
    colores.textoSecundario = QColor("#9A9A9A");
    colores.relleno = QColor("#2D2D2D");
    colores.seleccion = QColor("#2F4F78");
    colores.error = QColor("#F0817A");
    colores.x86 = QColor("#6CA8F7");
    colores.aarch64 = QColor("#5FC98F");
    colores.marcaX86 = QColor("#1F3350");
    colores.marcaAArch64 = QColor("#1D3B2B");
    colores.codigoComentario = QColor("#7C7C7C");
    return colores;
}

ColoresDeLaInterfaz coloresDeLaInterfaz() {
    if (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark) {
        return coloresDelTemaOscuro();
    }
    return coloresDelTemaClaro();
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
        QLabel[punto="x86"] { color: @x86; }
        QLabel[punto="aarch64"] { color: @aarch64; }
        QLabel#detalleDeLinea { color: @textoSecundario; }
        QLabel#detalleDeLinea[tono="regla"], QLabel#detalleDeLinea[tono="error"] { color: @texto; }

        QFrame[divisor="true"] { background: @linea; border: none; max-height: 1px; min-height: 1px; }

        QPlainTextEdit { background: transparent; border: none; }

        QScrollArea { background: transparent; border: none; }
        QWidget#conversacionDelAsistente { background: transparent; }
        QLabel#preguntaEnviada { background: @relleno; border-radius: 10px; padding: 8px 11px; }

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
    hoja.replace("@relleno", colores.relleno.name());
    hoja.replace("@x86", colores.x86.name());
    hoja.replace("@aarch64", colores.aarch64.name());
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

static QLabel* crearPuntoDeColor(const char* arquitectura, QWidget* padre) {
    auto* punto = new QLabel("●", padre);
    punto->setProperty("punto", arquitectura);
    return punto;
}

QLabel* crearPuntoDeX86(QWidget* padre) {
    return crearPuntoDeColor("x86", padre);
}

QLabel* crearPuntoDeAArch64(QWidget* padre) {
    return crearPuntoDeColor("aarch64", padre);
}

QFrame* crearLineaDivisoria(QWidget* padre) {
    auto* linea = new QFrame(padre);
    linea->setProperty("divisor", true);
    return linea;
}
