#include "ventana_traductor.hpp"
#include "editor_codigo.hpp"
#include "estilo_visual.hpp"
#include "panel_asistente.hpp"
#include "traductor.hpp"
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSplitter>
#include <QStyle>
#include <QTextBlock>
#include <QTextEdit>
#include <QToolTip>
#include <QVBoxLayout>
#include <vector>

static const char* kTextoSinCorrespondencia =
    "Coloca el cursor en una línea x86-64 traducida para ver las líneas AArch64 que le corresponden, "
    "o en una línea marcada para ver su error.";

// Los dos colores son translucidos para que el texto resaltado siga leyendose con tema claro u oscuro.
static QColor colorDeCorrespondencia(const QPlainTextEdit* editor) {
    QColor color = editor->palette().color(QPalette::Highlight);
    color.setAlpha(64);
    return color;
}

static QColor colorDeError() {
    QColor color = coloresDeLaInterfaz().error;
    color.setAlpha(60);
    return color;
}

// Pinta el fondo de las lineas indicadas, numeradas desde 1, y quita el resaltado anterior.
static void resaltarLineas(QPlainTextEdit* editor, const std::vector<int>& lineas, const QColor& colorDeFondo) {
    QList<QTextEdit::ExtraSelection> resaltados;
    for (int linea : lineas) {
        QTextBlock bloque = editor->document()->findBlockByNumber(linea - 1);
        if (!bloque.isValid()) {
            continue;
        }
        QTextEdit::ExtraSelection resaltado;
        resaltado.cursor = QTextCursor(bloque);
        resaltado.format.setBackground(colorDeFondo);
        resaltado.format.setProperty(QTextFormat::FullWidthSelection, true);
        resaltados.append(resaltado);
    }
    editor->setExtraSelections(resaltados);
}

// Linea de texto, numerada desde 1, que queda bajo el puntero. Devuelve 0 si no hay ninguna.
static int lineaBajoElPuntero(const QPlainTextEdit* editor, const QPoint& posicion) {
    QTextCursor cursor = editor->cursorForPosition(posicion);
    // cursorForPosition elige la linea mas cercana aunque el puntero este en la zona vacia inferior.
    QRect rectanguloDeLinea = editor->cursorRect(cursor);
    if (posicion.y() < rectanguloDeLinea.top() || posicion.y() > rectanguloDeLinea.bottom()) {
        return 0;
    }
    return cursor.blockNumber() + 1;
}

// Compone el globo de una linea traducida: que decia, en que se convirtio, por que y con que registros.
static QString componerGlobo(const MapeoTraduccion& mapeo) {
    QString codigoOrigen = QString::fromStdString(mapeo.codigoOrigen).toHtmlEscaped();
    QString codigoDestino = QString::fromStdString(mapeo.codigoDestino).toHtmlEscaped();
    codigoDestino.replace("\n", "<br>");
    QString regla = QString::fromStdString(mapeo.reglaId).toHtmlEscaped();
    QString explicacion = QString::fromStdString(mapeo.explicacionCorta).toHtmlEscaped();

    QString globo = QString("<p><b>x86-64, línea %1</b><br><code>%2</code></p>")
        .arg(mapeo.lineaOrigenX86).arg(codigoOrigen);
    globo += QString("<p><b>AArch64</b><br><code>%1</code></p>").arg(codigoDestino);
    globo += QString("<p><b>Regla %1</b><br>%2</p>").arg(regla, explicacion);

    if (!mapeo.registrosUsados.empty()) {
        QStringList correspondencias;
        for (const auto& registro : mapeo.registrosUsados) {
            correspondencias.append(QString("%1 → %2").arg(
                QString::fromStdString(registro.registroX86), QString::fromStdString(registro.registroAArch64)));
        }
        globo += QString("<p><b>Registros</b><br>%1</p>").arg(correspondencias.join(", "));
    }

    if (mapeo.lineasDestinoAArch64.size() > 1) {
        globo += QString("<p>Esta línea x86-64 se tradujo a %1 instrucciones AArch64.</p>")
            .arg(mapeo.lineasDestinoAArch64.size());
    }
    return globo;
}

// Tarjeta con un titulo y, debajo, el editor al que se refiere.
static QWidget* crearTarjetaDeEditor(const QString& titulo, const QString& leyenda, QPlainTextEdit* editor,
                                     QWidget* padre) {
    QFrame* tarjeta = crearTarjeta(padre);
    auto* encabezado = new QHBoxLayout;
    encabezado->addWidget(crearTituloDeTarjeta(titulo, editor, tarjeta));
    QLabel* textoDeLaLeyenda = crearTextoSecundario(leyenda, tarjeta);
    textoDeLaLeyenda->setWordWrap(false);
    encabezado->addWidget(textoDeLaLeyenda);
    encabezado->addStretch();

    auto* layout = new QVBoxLayout(tarjeta);
    layout->setContentsMargins(14, 12, 6, 8);
    layout->setSpacing(8);
    layout->addLayout(encabezado);
    layout->addWidget(editor);
    return tarjeta;
}

VentanaTraductor::VentanaTraductor(const std::filesystem::path& raizDelProyecto, int puertoDelAsistente,
                                   QWidget* padre)
    : QWidget(padre) {
    setWindowTitle("Traductor x86-64 a AArch64");
    resize(1280, 800);

    crearEditores();
    crearBotones();
    panelAsistente = new PanelAsistente(raizDelProyecto, puertoDelAsistente, kTiempoMaximoSinRespuestaMs, this);
    organizarVentana();
    conectarAcciones();
}

void VentanaTraductor::crearEditores() {
    entradaX86 = new EditorDeCodigo(this);
    entradaX86->setObjectName("entradaX86");
    entradaX86->setPlaceholderText("Escribe o carga código x86-64 en sintaxis Intel/NASM.");

    salidaAArch64 = new EditorDeCodigo(this);
    salidaAArch64->setObjectName("salidaAArch64");
    salidaAArch64->setReadOnly(true);
    salidaAArch64->setPlaceholderText("Aquí se mostrará el código traducido.");

    explicaciones = new QPlainTextEdit(this);
    explicaciones->setObjectName("explicaciones");
    explicaciones->setReadOnly(true);
    explicaciones->setPlaceholderText("Aquí se mostrarán las explicaciones y los diagnósticos.");
    QFont letraDeCodigo = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    letraDeCodigo.setPointSize(12);
    explicaciones->setFont(letraDeCodigo);
}

void VentanaTraductor::crearBotones() {
    botonTraducir = new QPushButton("&Traducir", this);
    botonTraducir->setObjectName("botonTraducir");
    // Es la accion principal de la ventana: la hoja de estilo la destaca.
    botonTraducir->setProperty("principal", true);
    botonLimpiar = new QPushButton("&Limpiar", this);
    botonLimpiar->setObjectName("botonLimpiar");
    botonCargar = new QPushButton("&Cargar", this);
    botonCargar->setObjectName("botonCargar");
    botonGuardar = new QPushButton("&Guardar", this);
    botonGuardar->setObjectName("botonGuardar");
    // Guardar solo se habilita cuando hay una traduccion vigente.
    botonGuardar->setEnabled(false);
}

// Arriba, el titulo con las acciones. Debajo, a la izquierda el codigo y sus explicaciones, y
// a la derecha el asistente, a toda la altura.
void VentanaTraductor::organizarVentana() {
    auto* titulo = new QLabel("Traductor x86-64 → AArch64", this);
    titulo->setObjectName("tituloDeLaVentana");
    QLabel* restricciones = crearTextoSecundario(
        "Subconjunto entero de 64 bits. Un programa cuya traducción no sería equivalente por "
        "sus flags, su uso de la pila o sus inmediatos se rechaza con un diagnóstico.", this);

    auto* presentacion = new QVBoxLayout;
    presentacion->setSpacing(2);
    presentacion->addWidget(titulo);
    presentacion->addWidget(restricciones);

    auto* encabezado = new QHBoxLayout;
    encabezado->setSpacing(8);
    encabezado->addLayout(presentacion, 1);
    encabezado->addWidget(botonCargar, 0, Qt::AlignBottom);
    encabezado->addWidget(botonGuardar, 0, Qt::AlignBottom);
    encabezado->addWidget(botonLimpiar, 0, Qt::AlignBottom);
    encabezado->addWidget(botonTraducir, 0, Qt::AlignBottom);

    auto* panelesDeCodigo = new QSplitter(Qt::Horizontal, this);
    panelesDeCodigo->addWidget(crearTarjetaDeEditor("&x86-64", "entrada", entradaX86, this));
    panelesDeCodigo->addWidget(crearTarjetaDeEditor("&AArch64", "salida", salidaAArch64, this));
    panelesDeCodigo->setStretchFactor(0, 1);
    panelesDeCodigo->setStretchFactor(1, 1);
    panelesDeCodigo->setChildrenCollapsible(false);

    detalleDeLinea = new QLabel(kTextoSinCorrespondencia, this);
    detalleDeLinea->setObjectName("detalleDeLinea");
    detalleDeLinea->setProperty("tono", "neutro");
    detalleDeLinea->setWordWrap(true);

    auto* zonaDeExplicaciones = new QWidget(this);
    auto* layoutDeExplicaciones = new QVBoxLayout(zonaDeExplicaciones);
    layoutDeExplicaciones->setContentsMargins(0, 0, 0, 0);
    layoutDeExplicaciones->setSpacing(10);
    layoutDeExplicaciones->addWidget(detalleDeLinea);
    layoutDeExplicaciones->addWidget(
        crearTarjetaDeEditor("&Explicaciones y diagnósticos", "de la última traducción", explicaciones, this), 1);

    auto* columnaDeTraduccion = new QSplitter(Qt::Vertical, this);
    columnaDeTraduccion->addWidget(panelesDeCodigo);
    columnaDeTraduccion->addWidget(zonaDeExplicaciones);
    columnaDeTraduccion->setStretchFactor(0, 2);
    columnaDeTraduccion->setStretchFactor(1, 1);
    columnaDeTraduccion->setChildrenCollapsible(false);

    QFrame* tarjetaDelAsistente = crearTarjeta(this);
    auto* layoutDelAsistente = new QVBoxLayout(tarjetaDelAsistente);
    layoutDelAsistente->setContentsMargins(14, 12, 14, 12);
    layoutDelAsistente->addWidget(panelAsistente);
    tarjetaDelAsistente->setMinimumWidth(320);

    auto* cuerpo = new QSplitter(Qt::Horizontal, this);
    cuerpo->addWidget(columnaDeTraduccion);
    cuerpo->addWidget(tarjetaDelAsistente);
    cuerpo->setStretchFactor(0, 5);
    cuerpo->setStretchFactor(1, 2);
    cuerpo->setChildrenCollapsible(false);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 14, 18, 16);
    layout->setSpacing(12);
    layout->addLayout(encabezado);
    layout->addWidget(cuerpo, 1);
}

void VentanaTraductor::conectarAcciones() {
    connect(botonTraducir, &QPushButton::clicked, this, &VentanaTraductor::traducir);
    connect(botonLimpiar, &QPushButton::clicked, this, &VentanaTraductor::limpiar);
    connect(botonCargar, &QPushButton::clicked, this, &VentanaTraductor::elegirEntrada);
    connect(botonGuardar, &QPushButton::clicked, this, &VentanaTraductor::elegirSalida);
    connect(entradaX86, &QPlainTextEdit::textChanged, this, &VentanaTraductor::atenderCambioDeLaEntrada);
    connect(entradaX86, &QPlainTextEdit::cursorPositionChanged, this, &VentanaTraductor::actualizarCorrespondencia);

    // La peticion de globo llega al area de texto de cada editor, no al editor mismo.
    entradaX86->viewport()->installEventFilter(this);
    salidaAArch64->viewport()->installEventFilter(this);
}

void VentanaTraductor::atenderCambioDeLaEntrada() {
    // El editor tambien avisa cuando solo cambia el color del codigo. La traduccion deja de
    // valer unicamente si cambia el texto.
    QString textoActual = entradaX86->toPlainText();
    if (textoActual == textoDeLaEntrada) {
        return;
    }
    textoDeLaEntrada = textoActual;
    invalidarResultado();
}

void VentanaTraductor::invalidarResultado() {
    salidaAArch64->clear();
    explicaciones->clear();
    botonGuardar->setEnabled(false);
    // Los mapeos anteriores numeran lineas de un texto que ya cambio.
    resultadoVigente = ResultadoTraduccion();
    actualizarCorrespondencia();
}

// Diagnosticos de una linea para el detalle bajo el codigo: codigo, mensaje y sugerencia.
// Vacio si la linea no tiene ninguno.
static QString componerDetalleDeLosErrores(const ResultadoTraduccion& resultado, int lineaX86) {
    QString detalle;
    for (const auto& diagnostico : resultado.diagnosticos) {
        if (diagnostico.numeroLinea != lineaX86) {
            continue;
        }
        if (!detalle.isEmpty()) {
            detalle += "<br>";
        }
        detalle += QString("<b>Línea %1</b> · error <b>%2</b> — %3")
            .arg(lineaX86)
            .arg(QString::fromStdString(diagnostico.codigo).toHtmlEscaped(),
                 QString::fromStdString(diagnostico.mensaje).toHtmlEscaped());
        if (!diagnostico.ayuda.sugerencia.empty()) {
            detalle += "<br>Sugerencia: " + QString::fromStdString(diagnostico.ayuda.sugerencia).toHtmlEscaped();
        }
    }
    return detalle;
}

void VentanaTraductor::mostrarDetalleDeLinea(const QString& texto, const char* tono) {
    detalleDeLinea->setText(texto);
    // El tono elige el color del recuadro en la hoja de estilo, que debe volver a aplicarse.
    detalleDeLinea->setProperty("tono", tono);
    detalleDeLinea->style()->unpolish(detalleDeLinea);
    detalleDeLinea->style()->polish(detalleDeLinea);
}

void VentanaTraductor::actualizarCorrespondencia() {
    int lineaX86 = entradaX86->textCursor().blockNumber() + 1;
    panelAsistente->fijarLineaSeleccionada(resultadoVigente, lineaX86);
    const MapeoTraduccion* mapeo = resultadoVigente.buscarMapeoPorLineaX86(lineaX86);

    // Comentarios, lineas vacias y entradas sin traducir no tienen correspondencia.
    // Si la traduccion se rechazo, en su lugar se marcan las lineas con error.
    if (mapeo == nullptr) {
        std::vector<int> lineasConError;
        for (const auto& diagnostico : resultadoVigente.diagnosticos) {
            lineasConError.push_back(diagnostico.numeroLinea);
        }
        resaltarLineas(entradaX86, lineasConError, colorDeError());
        resaltarLineas(salidaAArch64, {}, colorDeCorrespondencia(salidaAArch64));
        QString errores = componerDetalleDeLosErrores(resultadoVigente, lineaX86);
        if (errores.isEmpty()) {
            mostrarDetalleDeLinea(kTextoSinCorrespondencia, "neutro");
        } else {
            mostrarDetalleDeLinea(errores, "error");
        }
        return;
    }

    resaltarLineas(entradaX86, {lineaX86}, colorDeCorrespondencia(entradaX86));
    resaltarLineas(salidaAArch64, mapeo->lineasDestinoAArch64, colorDeCorrespondencia(salidaAArch64));

    // Desplaza la salida hasta la primera linea resaltada; el foco sigue en la entrada.
    if (!mapeo->lineasDestinoAArch64.empty()) {
        int primeraLinea = mapeo->lineasDestinoAArch64.front();
        QTextBlock primerBloque = salidaAArch64->document()->findBlockByNumber(primeraLinea - 1);
        salidaAArch64->setTextCursor(QTextCursor(primerBloque));
    }

    mostrarDetalleDeLinea(QString("<b>Línea %1</b> · regla <b>%2</b> — %3")
        .arg(lineaX86)
        .arg(QString::fromStdString(mapeo->reglaId).toHtmlEscaped(),
             QString::fromStdString(mapeo->explicacionCorta).toHtmlEscaped()), "regla");
}

QString VentanaTraductor::globoDeLineaX86(int lineaX86) const {
    const MapeoTraduccion* mapeo = resultadoVigente.buscarMapeoPorLineaX86(lineaX86);
    if (mapeo == nullptr) {
        return QString();
    }
    return componerGlobo(*mapeo);
}

QString VentanaTraductor::globoDeLineaAArch64(int lineaAArch64) const {
    const MapeoTraduccion* mapeo = resultadoVigente.buscarMapeoPorLineaAArch64(lineaAArch64);
    if (mapeo == nullptr) {
        return QString();
    }
    return componerGlobo(*mapeo);
}

QString VentanaTraductor::errorDeLineaX86(int lineaX86) const {
    QString errores;
    for (const auto& diagnostico : resultadoVigente.diagnosticos) {
        if (diagnostico.numeroLinea != lineaX86) {
            continue;
        }
        if (!errores.isEmpty()) {
            errores += "\n\n";
        }
        errores += QString::fromStdString(diagnostico.formatearConAyuda());
    }
    return errores;
}

bool VentanaTraductor::eventFilter(QObject* observado, QEvent* evento) {
    bool vieneDeLaEntrada = observado == entradaX86->viewport();
    bool vieneDeLaSalida = observado == salidaAArch64->viewport();
    if (evento->type() != QEvent::ToolTip || (!vieneDeLaEntrada && !vieneDeLaSalida)) {
        return QWidget::eventFilter(observado, evento);
    }

    auto* peticionDeGlobo = static_cast<QHelpEvent*>(evento);
    QString globo;
    if (vieneDeLaEntrada) {
        int lineaX86 = lineaBajoElPuntero(entradaX86, peticionDeGlobo->pos());
        globo = globoDeLineaX86(lineaX86);
        if (globo.isEmpty()) {
            // Sin traduccion vigente, el globo explica el error de la linea, si lo tiene.
            QString errores = errorDeLineaX86(lineaX86).toHtmlEscaped();
            if (!errores.isEmpty()) {
                globo = "<p>" + errores.replace("\n", "<br>") + "</p>";
            }
        }
    } else {
        globo = globoDeLineaAArch64(lineaBajoElPuntero(salidaAArch64, peticionDeGlobo->pos()));
    }

    if (globo.isEmpty()) {
        QToolTip::hideText();
    } else {
        QToolTip::showText(peticionDeGlobo->globalPos(), globo, static_cast<QWidget*>(observado));
    }
    return true;
}

void VentanaTraductor::traducir() {
    ResultadoTraduccion resultado = Traductor::traducir(entradaX86->toPlainText().toStdString());
    invalidarResultado();
    if (resultado.esExitoso()) {
        salidaAArch64->setPlainText(QString::fromStdString(resultado.codigoGenerado));
        explicaciones->setPlainText(QString::fromStdString(resultado.explicacionesFormateadas()));
        botonGuardar->setEnabled(!resultado.codigoGenerado.empty());
    }
    for (const auto& diagnostico : resultado.diagnosticos) {
        explicaciones->appendPlainText(QString::fromStdString(diagnostico.formatearConAyuda()));
    }
    // Se conserva tambien un resultado rechazado: sus diagnosticos marcan las lineas con error.
    resultadoVigente = resultado;
    actualizarCorrespondencia();
}

void VentanaTraductor::limpiar() {
    // Reemplazar la seleccion cuenta como una edicion del usuario, asi que Deshacer recupera
    // la entrada anterior. setPlainText o clear borrarian ese historial.
    entradaX86->selectAll();
    entradaX86->insertPlainText(QString());
    invalidarResultado();
    entradaX86->setFocus();
}

void VentanaTraductor::elegirEntrada() {
    QString ruta = QFileDialog::getOpenFileName(this, "Cargar código x86-64", QString(),
        "Ensamblador (*.s *.asm);;Todos los archivos (*)");
    if (!ruta.isEmpty()) {
        cargarArchivo(ruta);
    }
}

void VentanaTraductor::elegirSalida() {
    QString ruta = QFileDialog::getSaveFileName(this, "Guardar código AArch64", QString(),
        "Ensamblador (*.s *.asm);;Todos los archivos (*)");
    if (!ruta.isEmpty()) {
        guardarArchivo(ruta);
    }
}

void VentanaTraductor::mostrarErrorArchivo(const QString& mensaje) {
    explicaciones->appendPlainText(mensaje);
}

bool VentanaTraductor::cargarArchivo(const QString& ruta) {
    QFile archivo(ruta);
    if (!archivo.open(QIODevice::ReadOnly)) {
        mostrarErrorArchivo("No se pudo cargar el archivo: " + archivo.errorString());
        return false;
    }
    QByteArray contenido = archivo.readAll();
    if (archivo.error() != QFileDevice::NoError) {
        mostrarErrorArchivo("No se pudo leer el archivo: " + archivo.errorString());
        return false;
    }
    // Igual que en limpiar: se reemplaza la seleccion para conservar el historial de Deshacer.
    entradaX86->selectAll();
    entradaX86->insertPlainText(QString::fromUtf8(contenido));
    return true;
}

bool VentanaTraductor::guardarArchivo(const QString& ruta) {
    if (!botonGuardar->isEnabled()) {
        mostrarErrorArchivo("Traduce la entrada actual antes de guardar una salida.");
        return false;
    }
    QSaveFile archivo(ruta);
    if (!archivo.open(QIODevice::WriteOnly)) {
        mostrarErrorArchivo("No se pudo guardar el archivo: " + archivo.errorString());
        return false;
    }
    QByteArray contenido = salidaAArch64->toPlainText().toUtf8();
    if (archivo.write(contenido) != contenido.size()) {
        mostrarErrorArchivo("No se pudo escribir el archivo: " + archivo.errorString());
        return false;
    }
    if (!archivo.commit()) {
        mostrarErrorArchivo("No se pudo finalizar el guardado: " + archivo.errorString());
        return false;
    }
    return true;
}
