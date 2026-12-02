#include "ayuda_pruebas_graficas.hpp"
#include "editor_codigo.hpp"
#include "estilo_visual.hpp"
#include "ventana_traductor.hpp"
#include <QApplication>
#include <QFile>
#include <QHelpEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextLayout>
#include <QToolTip>
#include <cassert>
#include <filesystem>
#include <iostream>

static QByteArray leerArchivo(const QString& ruta) {
    QFile archivo(ruta);
    assert(archivo.open(QIODevice::ReadOnly));
    QByteArray contenido = archivo.readAll();
    assert(archivo.error() == QFileDevice::NoError);
    return contenido;
}

static void escribirArchivo(const QString& ruta, const QByteArray& contenido) {
    QFile archivo(ruta);
    assert(archivo.open(QIODevice::WriteOnly));
    assert(archivo.write(contenido) == contenido.size());
}

static void moverCursorALinea(QPlainTextEdit* editor, int linea) {
    editor->setTextCursor(QTextCursor(editor->document()->findBlockByNumber(linea - 1)));
}

// Pide el globo como lo haria el puntero detenido sobre la linea indicada del editor.
static void pedirGlobo(QPlainTextEdit* editor, int linea) {
    QPoint sobreLaLinea = editor->cursorRect(QTextCursor(editor->document()->findBlockByNumber(linea - 1))).center();
    QHelpEvent peticion(QEvent::ToolTip, sobreLaLinea, editor->viewport()->mapToGlobal(sobreLaLinea));
    QApplication::sendEvent(editor->viewport(), &peticion);
}

// Formato con el que el editor muestra el caracter de una posicion de la linea. Vacio si la
// posicion no tiene ninguno propio.
static QTextCharFormat formatoDelCodigo(const QTextBlock& linea, int posicion) {
    for (const QTextLayout::FormatRange& tramo : linea.layout()->formats()) {
        if (posicion >= tramo.start && posicion < tramo.start + tramo.length) {
            return tramo.format;
        }
    }
    return QTextCharFormat();
}

static bool tieneColor(const QTextBlock& linea, int posicion, const QColor& color) {
    QTextCharFormat formato = formatoDelCodigo(linea, posicion);
    return formato.hasProperty(QTextFormat::ForegroundBrush) && formato.foreground().color() == color;
}

static bool sinColorPropio(const QTextBlock& linea, int posicion) {
    return !formatoDelCodigo(linea, posicion).hasProperty(QTextFormat::ForegroundBrush);
}

// El editor de codigo numera las lineas y distingue comentario, etiqueta e instruccion sin
// modificar el texto.
static void probarEditorDeCodigo() {
    EditorDeCodigo editor(ArquitecturaDelCodigo::X86);
    ColoresDeLaInterfaz colores = coloresDeLaInterfaz();

    const QString codigo = "inicio: mov rax, 42 ; valor\n    str x19, [sp, #-16]!\n; solo comentario\nfin:\n";
    editor.setPlainText(codigo);
    QCoreApplication::processEvents();

    // La etiqueta se destaca con el grosor de la letra; la instruccion y el comentario, con un
    // color cada uno. Operandos y numeros quedan con el color del texto.
    QTextBlock primera = editor.document()->findBlockByNumber(0);
    assert(formatoDelCodigo(primera, 0).fontWeight() == QFont::DemiBold && sinColorPropio(primera, 0));
    assert(tieneColor(primera, 8, colores.x86));
    assert(sinColorPropio(primera, 12) && sinColorPropio(primera, 17));
    assert(tieneColor(primera, 20, colores.codigoComentario));
    assert(tieneColor(primera, 26, colores.codigoComentario));

    QTextBlock segunda = editor.document()->findBlockByNumber(1);
    assert(tieneColor(segunda, 4, colores.x86));
    assert(sinColorPropio(segunda, 9) && sinColorPropio(segunda, 18));

    // Una linea de comentario no tiene instruccion, y una etiqueta sola tampoco.
    QTextBlock tercera = editor.document()->findBlockByNumber(2);
    assert(tieneColor(tercera, 0, colores.codigoComentario) && tieneColor(tercera, 2, colores.codigoComentario));
    QTextBlock cuarta = editor.document()->findBlockByNumber(3);
    assert(formatoDelCodigo(cuarta, 0).fontWeight() == QFont::DemiBold);
    assert(cuarta.layout()->formats().size() == 1);

    // Colorear, y volver a hacerlo al cambiar el tema del sistema, no modifica el texto ni lo
    // añade al historial de deshacer.
    QEvent cambioDePaleta(QEvent::PaletteChange);
    QCoreApplication::sendEvent(&editor, &cambioDePaleta);
    QCoreApplication::processEvents();
    assert(editor.toPlainText() == codigo);
    assert(tieneColor(primera, 8, colores.x86));

    // La instruccion lleva el color de la arquitectura del editor: azul en x86-64, verde en AArch64.
    EditorDeCodigo editorDeDestino(ArquitecturaDelCodigo::AArch64);
    editorDeDestino.setPlainText("    str x19, [sp, #-16]!\n");
    QCoreApplication::processEvents();
    assert(tieneColor(editorDeDestino.document()->findBlockByNumber(0), 4, colores.aarch64));
    assert(colores.x86 != colores.aarch64);

    // La franja de numeros se ensancha cuando las lineas pasan a tener tres cifras.
    int anchoConPocasLineas = editor.anchoDeLaFranjaDeNumeros();
    assert(anchoConPocasLineas > 0);
    editor.setPlainText(QString("ret\n").repeated(120));
    assert(editor.anchoDeLaFranjaDeNumeros() > anchoConPocasLineas);
}

int main(int argc, char* argv[]) {
    QApplication aplicacion(argc, argv);
    // El mismo aspecto que la aplicacion: la captura que se guarda al final lo refleja.
    aplicarEstiloVisual(aplicacion);
    probarEditorDeCodigo();
    // El asistente no tiene servicio al que consultar: la ventana debe funcionar igual.
    int puertoDelAsistente = puertoSinServicio();
    VentanaTraductor ventana(std::filesystem::path(RAIZ_PROYECTO), puertoDelAsistente);
    auto* entrada = ventana.findChild<QPlainTextEdit*>("entradaX86");
    auto* salida = ventana.findChild<QPlainTextEdit*>("salidaAArch64");
    auto* explicaciones = ventana.findChild<QPlainTextEdit*>("explicaciones");
    auto* traducir = ventana.findChild<QPushButton*>("botonTraducir");
    auto* limpiar = ventana.findChild<QPushButton*>("botonLimpiar");
    auto* cargar = ventana.findChild<QPushButton*>("botonCargar");
    auto* guardar = ventana.findChild<QPushButton*>("botonGuardar");
    assert(entrada && salida && explicaciones && traducir && limpiar && cargar && guardar);
    assert(!entrada->isReadOnly());
    assert(salida->isReadOnly() && explicaciones->isReadOnly());
    assert(entrada->toPlainText().isEmpty() && salida->toPlainText().isEmpty());
    assert(!guardar->isEnabled());

    entrada->setPlainText("mov rax, 42\nadd rax, 8\nret\n");
    traducir->click();
    const QString codigoEsperado = "    mov x0, #42\n    add x0, x0, #8\n    ret\n";
    assert(salida->toPlainText() == codigoEsperado);
    assert(explicaciones->toPlainText().contains("MOV_REG_IMM"));
    assert(explicaciones->toPlainText().contains("ARITH_ADD_IMM"));
    assert(guardar->isEnabled());

    // Correspondencia visual: el cursor queda en la linea 1 tras cargar el texto.
    auto* detalle = ventana.findChild<QLabel*>("detalleDeLinea");
    assert(detalle);
    assert(salida->extraSelections().size() == 1);
    assert(salida->extraSelections()[0].cursor.blockNumber() == 0);
    assert(detalle->text().contains("MOV_REG_IMM"));
    moverCursorALinea(entrada, 2);
    assert(entrada->extraSelections().size() == 1);
    assert(entrada->extraSelections()[0].cursor.blockNumber() == 1);
    assert(salida->extraSelections().size() == 1);
    assert(salida->extraSelections()[0].cursor.blockNumber() == 1);
    assert(detalle->text().contains("Línea 2") && detalle->text().contains("ARITH_ADD_IMM"));
    assert(detalle->property("tono").toString() == "regla");
    // Cada lado se marca con el color de su arquitectura.
    assert(entrada->extraSelections()[0].format.background().color() == coloresDeLaInterfaz().marcaX86);
    assert(salida->extraSelections()[0].format.background().color() == coloresDeLaInterfaz().marcaAArch64);
    // Mover el cursor no es una edicion: la traduccion sigue vigente.
    assert(salida->toPlainText() == codigoEsperado && guardar->isEnabled());
    // Volver a colorear el codigo tampoco lo es.
    QEvent cambioDePaleta(QEvent::PaletteChange);
    QCoreApplication::sendEvent(entrada, &cambioDePaleta);
    QCoreApplication::processEvents();
    assert(salida->toPlainText() == codigoEsperado && guardar->isEnabled());
    assert(dynamic_cast<EditorDeCodigo*>(entrada) != nullptr && dynamic_cast<EditorDeCodigo*>(salida) != nullptr);

    // Globos: la misma explicacion desde la linea x86-64 y desde su linea AArch64.
    QString globoDeSuma = ventana.globoDeLineaX86(2);
    assert(globoDeSuma.contains("add rax, 8") && globoDeSuma.contains("add x0, x0, #8"));
    assert(globoDeSuma.contains("ARITH_ADD_IMM") && globoDeSuma.contains("rax → x0"));
    assert(!globoDeSuma.contains("instrucciones AArch64"));
    assert(ventana.globoDeLineaAArch64(2) == globoDeSuma);
    // ret no usa registros como operandos: el globo no los menciona.
    assert(ventana.globoDeLineaX86(3).contains("RET_SIMPLE") && !ventana.globoDeLineaX86(3).contains("Registros"));
    assert(ventana.globoDeLineaX86(99).isEmpty() && ventana.globoDeLineaAArch64(0).isEmpty());

    QTemporaryDir carpeta;
    assert(carpeta.isValid());
    QString rutaSalida = carpeta.filePath("salida árm.s");
    assert(ventana.guardarArchivo(rutaSalida));
    assert(leerArchivo(rutaSalida) == codigoEsperado.toUtf8());

    assert(!ventana.cargarArchivo(carpeta.filePath("ausente.s")));
    assert(entrada->toPlainText() == "mov rax, 42\nadd rax, 8\nret\n");
    assert(salida->toPlainText() == codigoEsperado);
    assert(guardar->isEnabled());
    assert(explicaciones->toPlainText().contains("No se pudo cargar"));

    assert(!ventana.guardarArchivo(carpeta.path()));
    assert(salida->toPlainText() == codigoEsperado);
    assert(leerArchivo(rutaSalida) == codigoEsperado.toUtf8());
    assert(explicaciones->toPlainText().contains("No se pudo guardar"));

    entrada->appendPlainText("; cambio de entrada");
    assert(salida->extraSelections().isEmpty() && entrada->extraSelections().isEmpty());
    assert(!detalle->text().contains("regla"));
    assert(detalle->property("tono").toString() == "neutro");
    assert(ventana.globoDeLineaX86(2).isEmpty() && ventana.globoDeLineaAArch64(2).isEmpty());
    assert(salida->toPlainText().isEmpty());
    assert(explicaciones->toPlainText().isEmpty());
    assert(!guardar->isEnabled());
    assert(!ventana.guardarArchivo(rutaSalida));
    assert(leerArchivo(rutaSalida) == codigoEsperado.toUtf8());

    entrada->setPlainText("; comentario\nmov eax, 1\nret\n");
    traducir->click();
    assert(salida->toPlainText().isEmpty());
    assert(!guardar->isEnabled());
    assert(explicaciones->toPlainText().contains("linea 2: [E021]"));
    // Una traduccion rechazada no deja correspondencias.
    moverCursorALinea(entrada, 2);
    assert(salida->extraSelections().isEmpty() && !detalle->text().contains("regla"));
    // En su lugar, el detalle bajo el codigo explica el error de la linea del cursor.
    assert(detalle->property("tono").toString() == "error");
    assert(detalle->text().contains("Línea 2") && detalle->text().contains("error <b>E021</b>"));
    assert(detalle->text().contains("Sugerencia: use un registro de 64 bits"));
    moverCursorALinea(entrada, 3);
    assert(detalle->property("tono").toString() == "neutro" && !detalle->text().contains("E021"));
    moverCursorALinea(entrada, 2);

    // Errores legibles: categoria y sugerencia en el panel, y la linea marcada en la entrada.
    assert(explicaciones->toPlainText().contains("categoria: Registro no soportado"));
    assert(explicaciones->toPlainText().contains("sugerencia: use un registro de 64 bits"));
    assert(entrada->extraSelections().size() == 1);
    assert(entrada->extraSelections()[0].cursor.blockNumber() == 1);
    assert(ventana.errorDeLineaX86(2).contains("[E021]") && ventana.errorDeLineaX86(2).contains("sugerencia:"));
    assert(ventana.errorDeLineaX86(1).isEmpty() && ventana.errorDeLineaX86(3).isEmpty());
    assert(ventana.globoDeLineaX86(2).isEmpty());

    // Dos errores en lineas distintas marcan dos lineas; una instruccion excluida dice su familia.
    entrada->setPlainText("vmovaps ymm0, ymm1\nmov rax, 1\nja fin\nfin: ret\n");
    traducir->click();
    assert(entrada->extraSelections().size() == 2);
    assert(entrada->extraSelections()[0].cursor.blockNumber() == 0);
    assert(entrada->extraSelections()[1].cursor.blockNumber() == 2);
    assert(explicaciones->toPlainText().contains("la instruccion 'vmovaps' no pertenece al subconjunto soportado"));
    assert(explicaciones->toPlainText().contains("categoria: AVX (SIMD)"));
    assert(ventana.errorDeLineaX86(3).contains("categoria: Salto sin signo"));
    assert(ventana.errorDeLineaX86(2).isEmpty());

    // Las comprobaciones siguientes continuan desde la entrada rechazada anterior.
    entrada->setPlainText("; comentario\nmov eax, 1\nret\n");
    traducir->click();

    QString rutaEntrada = carpeta.filePath("entrada x86.s");
    escribirArchivo(rutaEntrada, "; Comentario\nmov rax, 7\nret\n");
    assert(ventana.cargarArchivo(rutaEntrada));
    assert(entrada->toPlainText() == "; Comentario\nmov rax, 7\nret\n");
    assert(salida->toPlainText().isEmpty() && explicaciones->toPlainText().isEmpty());
    assert(!guardar->isEnabled());
    entrada->undo();
    assert(entrada->toPlainText() == "; comentario\nmov eax, 1\nret\n");
    entrada->redo();
    assert(entrada->toPlainText() == "; Comentario\nmov rax, 7\nret\n");
    traducir->click();
    assert(salida->toPlainText() == "    mov x0, #7\n    ret\n");
    // Una traduccion aceptada no deja errores de la anterior.
    assert(ventana.errorDeLineaX86(1).isEmpty() && ventana.errorDeLineaX86(2).isEmpty());
    assert(guardar->isEnabled());
    assert(ventana.guardarArchivo(rutaSalida));
    assert(leerArchivo(rutaSalida) == "    mov x0, #7\n    ret\n");

    limpiar->click();
    assert(entrada->toPlainText().isEmpty() && salida->toPlainText().isEmpty());
    assert(explicaciones->toPlainText().isEmpty() && !guardar->isEnabled());
    entrada->undo();
    assert(entrada->toPlainText() == "; Comentario\nmov rax, 7\nret\n");
    assert(salida->toPlainText().isEmpty() && !guardar->isEnabled());
    limpiar->click();
    traducir->click();
    assert(salida->toPlainText().isEmpty() && !guardar->isEnabled());

    // Un comentario no tiene correspondencia; un call corresponde a tres lineas AArch64.
    entrada->setPlainText("; comentario\nmov rax, 7\ncall f\nret\nf: ret\n");
    traducir->click();
    assert(salida->extraSelections().isEmpty() && !detalle->text().contains("regla"));
    moverCursorALinea(entrada, 3);
    assert(salida->extraSelections().size() == 3);
    assert(salida->extraSelections()[0].cursor.blockNumber() == 1);
    assert(salida->extraSelections()[1].cursor.blockNumber() == 2);
    assert(salida->extraSelections()[2].cursor.blockNumber() == 3);
    assert(detalle->text().contains("Línea 3") && detalle->text().contains("CALL_DIRECT"));
    moverCursorALinea(entrada, 5);
    assert(salida->extraSelections().size() == 1);
    assert(salida->extraSelections()[0].cursor.blockNumber() == 5);

    // El globo de cualquiera de las tres lineas de un call explica por que son tres.
    assert(ventana.globoDeLineaX86(1).isEmpty());
    for (int lineaAArch64 : {2, 3, 4}) {
        QString globoDeLlamada = ventana.globoDeLineaAArch64(lineaAArch64);
        assert(globoDeLlamada.contains("call f") && globoDeLlamada.contains("CALL_DIRECT"));
        assert(globoDeLlamada.contains("se tradujo a 3 instrucciones AArch64"));
        assert(globoDeLlamada.contains("str x30, [sp, #-16]!<br>bl f<br>ldr x30, [sp], #16"));
    }

    // Asistente: la pregunta se refiere a la linea del cursor, y sin servicio del modelo la
    // ventana lo indica y conserva la traduccion.
    auto* contextoDelAsistente = ventana.findChild<QLabel*>("contextoDelAsistente");
    auto* estadoDelAsistente = ventana.findChild<QLabel*>("estadoDelAsistente");
    auto* preguntaAlAsistente = ventana.findChild<QLineEdit*>("preguntaAlAsistente");
    auto* preguntar = ventana.findChild<QPushButton*>("botonPreguntar");
    assert(contextoDelAsistente && estadoDelAsistente && preguntaAlAsistente && preguntar);
    assert(contextoDelAsistente->text().contains("línea 5"));
    moverCursorALinea(entrada, 1);
    assert(contextoDelAsistente->text().contains("Pregunta general"));
    moverCursorALinea(entrada, 3);
    assert(contextoDelAsistente->text().contains("línea 3"));
    QString salidaAntesDePreguntar = salida->toPlainText();
    preguntaAlAsistente->setText("¿Por qué son tres instrucciones?");
    preguntar->click();
    assert(esperarHasta([preguntar]() { return preguntar->isEnabled(); }));
    assert(estadoDelAsistente->text().contains("El asistente no está disponible"));
    assert(salida->toPlainText() == salidaAntesDePreguntar && guardar->isEnabled());
    assert(salida->extraSelections().size() == 3);
    // Al cambiar la entrada, la linea deja de tener traduccion por la que preguntar.
    entrada->appendPlainText("; otro cambio");
    assert(contextoDelAsistente->text().contains("Pregunta general"));

    if (argc == 2) {
        entrada->setPlainText("mov rax, 42\ncall doble\nret\ndoble: add rax, rax\nret\n");
        traducir->click();
        moverCursorALinea(entrada, 2);
        ventana.show();
        aplicacion.processEvents();

        // Con la ventana visible, la peticion de globo recorre el mismo camino que el puntero.
        pedirGlobo(entrada, 2);
        assert(QToolTip::text().contains("CALL_DIRECT") && QToolTip::text().contains("call doble"));
        pedirGlobo(salida, 5);
        assert(QToolTip::text().contains("RET_SIMPLE"));
        pedirGlobo(salida, 6);
        assert(QToolTip::text().contains("doble: add rax, rax") && QToolTip::text().contains("rax → x0"));
        QToolTip::hideText();

        assert(ventana.grab().save(QString::fromLocal8Bit(argv[1])));
    }
    std::cout << "Doble panel, traducción, diagnósticos, archivos y asistente sin servicio comprobados.\n";
    return 0;
}
