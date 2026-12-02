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
    colores.fondo = QColor("#F3F4F8");
    colores.superficie = QColor("#FFFFFF");
    colores.superficieSuave = QColor("#F6F7FA");
    colores.borde = QColor("#DFE2EA");
    colores.texto = QColor("#1D2130");
    colores.textoSecundario = QColor("#687083");
    colores.acento = QColor("#4F46E5");
    colores.textoSobreAcento = QColor("#FFFFFF");
    colores.error = QColor("#D92D20");
    colores.codigoInstruccion = QColor("#4338CA");
    colores.codigoEtiqueta = QColor("#B4540A");
    colores.codigoNumero = QColor("#0E7C66");
    colores.codigoComentario = QColor("#8A91A1");
    return colores;
}

static ColoresDeLaInterfaz coloresDelTemaOscuro() {
    ColoresDeLaInterfaz colores;
    colores.fondo = QColor("#14161B");
    colores.superficie = QColor("#1D2027");
    colores.superficieSuave = QColor("#252932");
    colores.borde = QColor("#323742");
    colores.texto = QColor("#E7E9EF");
    colores.textoSecundario = QColor("#9BA3B4");
    colores.acento = QColor("#818CF8");
    colores.textoSobreAcento = QColor("#14161B");
    colores.error = QColor("#F97066");
    colores.codigoInstruccion = QColor("#A5B4FC");
    colores.codigoEtiqueta = QColor("#FDBA74");
    colores.codigoNumero = QColor("#5EEAD4");
    colores.codigoComentario = QColor("#7C8496");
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
    paleta.setColor(QPalette::Base, colores.superficie);
    paleta.setColor(QPalette::AlternateBase, colores.superficieSuave);
    paleta.setColor(QPalette::Text, colores.texto);
    paleta.setColor(QPalette::PlaceholderText, colores.textoSecundario);
    paleta.setColor(QPalette::Button, colores.superficie);
    paleta.setColor(QPalette::ButtonText, colores.texto);
    paleta.setColor(QPalette::Highlight, colores.acento);
    paleta.setColor(QPalette::HighlightedText, colores.textoSobreAcento);
    paleta.setColor(QPalette::ToolTipBase, colores.superficie);
    paleta.setColor(QPalette::ToolTipText, colores.texto);
    paleta.setColor(QPalette::Mid, colores.borde);
    paleta.setColor(QPalette::Disabled, QPalette::ButtonText, colores.textoSecundario);
    paleta.setColor(QPalette::Disabled, QPalette::Text, colores.textoSecundario);
    paleta.setColor(QPalette::Disabled, QPalette::WindowText, colores.textoSecundario);
    return paleta;
}

// La hoja de estilo define las formas: bordes redondeados, rellenos y espacios. Los colores del
// texto y de los fondos generales vienen de la paleta.
static QString componerHojaDeEstilo(const ColoresDeLaInterfaz& colores) {
    QString hoja = R"(
        *[tarjeta="true"] {
            background: @superficie;
            border: 1px solid @borde;
            border-radius: 12px;
        }
        QLabel { background: transparent; border: none; }
        QLabel#tituloDeLaVentana { font-size: 20px; font-weight: 600; }
        QLabel[tituloDeTarjeta="true"] { font-size: 13px; font-weight: 600; }
        QLabel[secundario="true"] { color: @textoSecundario; font-size: 12px; }

        QLabel#detalleDeLinea {
            background: @superficie;
            border: 1px solid @borde;
            border-radius: 10px;
            padding: 9px 12px;
            color: @textoSecundario;
        }
        QLabel#detalleDeLinea[tono="regla"] {
            background: @acentoMuySuave;
            border: 1px solid @acentoSuave;
            color: @texto;
        }
        QLabel#detalleDeLinea[tono="error"] {
            background: @errorMuySuave;
            border: 1px solid @errorSuave;
            color: @texto;
        }

        QPlainTextEdit { background: transparent; border: none; }
        QPlainTextEdit#respuestaDelAsistente {
            background: @superficieSuave;
            border: 1px solid @borde;
            border-radius: 10px;
            padding: 6px;
        }

        QLineEdit {
            background: @superficieSuave;
            border: 1px solid @borde;
            border-radius: 8px;
            padding: 7px 10px;
        }
        QLineEdit:focus { border: 1px solid @acento; }

        QPushButton {
            background: @superficie;
            border: 1px solid @borde;
            border-radius: 8px;
            padding: 6px 14px;
            font-weight: 500;
        }
        QPushButton:hover { background: @superficieSuave; }
        QPushButton:pressed { background: @borde; }
        QPushButton:focus { border: 1px solid @acento; }
        QPushButton:disabled { color: @textoSecundario; background: @superficieSuave; }
        QPushButton[principal="true"] {
            background: @acento;
            border: 1px solid @acento;
            color: @textoSobreAcento;
            font-weight: 600;
        }
        QPushButton[principal="true"]:hover { background: @acentoIntenso; }
        QPushButton[principal="true"]:pressed { background: @acentoIntenso; }
        QPushButton[principal="true"]:disabled {
            background: @borde;
            border: 1px solid @borde;
            color: @textoSecundario;
        }

        QCheckBox { spacing: 8px; }
        QCheckBox::indicator {
            width: 14px;
            height: 14px;
            border: 1px solid @textoSecundario;
            border-radius: 4px;
            background: @superficieSuave;
        }
        QCheckBox::indicator:checked {
            border: 4px solid @superficieSuave;
            background: @acento;
            width: 8px;
            height: 8px;
        }

        QSplitter::handle { background: transparent; }
        QSplitter::handle:horizontal { width: 10px; }
        QSplitter::handle:vertical { height: 10px; }

        QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
        QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
        QScrollBar::handle { background: @borde; border-radius: 3px; }
        QScrollBar::handle:vertical { min-height: 28px; }
        QScrollBar::handle:horizontal { min-width: 28px; }
        QScrollBar::handle:hover { background: @textoSecundario; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

        QToolTip {
            background: @superficie;
            color: @texto;
            border: 1px solid @borde;
            padding: 6px;
        }
    )";

    hoja.replace("@superficieSuave", colores.superficieSuave.name());
    hoja.replace("@superficie", colores.superficie.name());
    hoja.replace("@borde", colores.borde.name());
    hoja.replace("@textoSecundario", colores.textoSecundario.name());
    hoja.replace("@textoSobreAcento", colores.textoSobreAcento.name());
    hoja.replace("@texto", colores.texto.name());
    hoja.replace("@errorMuySuave", conOpacidad(colores.error, 20));
    hoja.replace("@errorSuave", conOpacidad(colores.error, 80));
    hoja.replace("@acentoMuySuave", conOpacidad(colores.acento, 22));
    hoja.replace("@acentoSuave", conOpacidad(colores.acento, 70));
    hoja.replace("@acentoIntenso", colores.acento.darker(112).name());
    hoja.replace("@acento", colores.acento.name());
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

QFrame* crearTarjeta(QWidget* padre) {
    auto* tarjeta = new QFrame(padre);
    tarjeta->setProperty("tarjeta", true);
    return tarjeta;
}

QLabel* crearTituloDeTarjeta(const QString& titulo, QWidget* controlAsociado, QWidget* padre) {
    auto* etiqueta = new QLabel(titulo, padre);
    etiqueta->setProperty("tituloDeTarjeta", true);
    etiqueta->setBuddy(controlAsociado);
    return etiqueta;
}

QLabel* crearTextoSecundario(const QString& texto, QWidget* padre) {
    auto* etiqueta = new QLabel(texto, padre);
    etiqueta->setProperty("secundario", true);
    etiqueta->setWordWrap(true);
    return etiqueta;
}
