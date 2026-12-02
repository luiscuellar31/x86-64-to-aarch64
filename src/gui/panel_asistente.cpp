#include "panel_asistente.hpp"
#include "base_conocimiento.hpp"
#include "contexto_de_linea.hpp"
#include "estilo_visual.hpp"
#include <QCheckBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextCursor>
#include <QUrl>
#include <QVBoxLayout>
#include <exception>

// El servicio contesta enseguida si esta en marcha: basta una espera corta para saberlo.
static const int kTiempoMaximoDeComprobacionMs = 3000;
// Mismo limite de salida con el que se midio el modelo.
static const int kMaximoDeTokens = 2048;

static const char* kTextoSinLinea =
    "Pregunta general. Para preguntar por una línea, coloca el cursor en una línea traducida o con error.";

// Cuerpo de la consulta en el formato de conversacion de llama-server.
static QByteArray componerCuerpoDeLaConsulta(const ConsultaAlModelo& consulta, bool conRazonamiento) {
    QJsonObject mensajeDeSistema;
    mensajeDeSistema["role"] = "system";
    mensajeDeSistema["content"] = QString::fromStdString(consulta.instrucciones);
    QJsonObject mensajeDeUsuario;
    mensajeDeUsuario["role"] = "user";
    mensajeDeUsuario["content"] = QString::fromStdString(consulta.mensaje);
    QJsonArray mensajes;
    mensajes.append(mensajeDeSistema);
    mensajes.append(mensajeDeUsuario);

    // El modelo elegido razona si no se le indica lo contrario, y razonando tarda varias veces mas.
    QJsonObject opcionesDeLaPlantilla;
    opcionesDeLaPlantilla["enable_thinking"] = conRazonamiento;

    QJsonObject cuerpo;
    cuerpo["messages"] = mensajes;
    // Temperatura cero y semilla fija: la misma pregunta sobre el mismo material da la misma respuesta.
    cuerpo["temperature"] = 0;
    cuerpo["seed"] = 1;
    cuerpo["max_tokens"] = kMaximoDeTokens;
    cuerpo["chat_template_kwargs"] = opcionesDeLaPlantilla;
    if (conRazonamiento) {
        cuerpo["thinking_budget_tokens"] = kTokensDeRazonamiento;
    }
    // El servicio envia la respuesta por partes, segun la genera, en vez de esperar a tenerla entera.
    cuerpo["stream"] = true;
    return QJsonDocument(cuerpo).toJson(QJsonDocument::Compact);
}

// Lo nuevo que trae un evento del servicio: texto de la respuesta en "content" o del razonamiento
// previo en "reasoning_content". Vacio si la linea no es un evento con novedades: el servicio
// tambien envia lineas en blanco y el aviso final "[DONE]".
static QJsonObject extraerNovedadDelEvento(const QByteArray& linea) {
    if (!linea.startsWith("data: ")) {
        return QJsonObject();
    }
    QJsonArray opciones = QJsonDocument::fromJson(linea.mid(6)).object()["choices"].toArray();
    if (opciones.isEmpty()) {
        return QJsonObject();
    }
    return opciones[0].toObject()["delta"].toObject();
}

// Lista numerada de lo que recibio el modelo, con los mismos numeros que usa su linea de fuentes.
// De cada fragmento se muestra el archivo y el titulo de su seccion: bastan para encontrarlo, y la
// ruta completa no cabe en un panel estrecho.
static QString describirMaterialEnviado(const ConsultaPreparada& consulta, int lineaDeLaConsulta) {
    QString material;
    if (!consulta.fragmentos.empty()) {
        material += "Fragmentos de la documentación que recibió el modelo:\n";
    }
    for (size_t indice = 0; indice < consulta.fragmentos.size(); ++indice) {
        const Fragmento& fragmento = consulta.fragmentos[indice].fragmento;
        std::string archivo = std::filesystem::path(fragmento.documento).filename().string();
        material += QString("[%1] %2 · %3\n")
            .arg(indice + 1)
            .arg(QString::fromStdString(archivo), QString::fromStdString(fragmento.titulo));
    }
    if (lineaDeLaConsulta > 0) {
        material += QString("También recibió los datos de la línea %1 del programa.\n").arg(lineaDeLaConsulta);
    }
    return material;
}

PanelAsistente::PanelAsistente(const std::filesystem::path& raizDelProyecto, int puertoDelServicio,
                               int tiempoMaximoSinRespuestaMs, QWidget* padre)
    : QWidget(padre), tiempoMaximoSinRespuestaMs(tiempoMaximoSinRespuestaMs) {
    // El equipo es fijo y solo el puerto es configurable: el panel no puede dirigirse a otro equipo.
    direccionDelServicio = QString("127.0.0.1:%1").arg(puertoDelServicio);

    red = new QNetworkAccessManager(this);
    // Ni un proxy del sistema ni una redireccion del servicio pueden llevar la consulta fuera del equipo.
    red->setProxy(QNetworkProxy::NoProxy);
    red->setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);

    crearControles();
    cargarDocumentacion(raizDelProyecto);
}

void PanelAsistente::crearControles() {
    pregunta = new QLineEdit(this);
    pregunta->setObjectName("preguntaAlAsistente");
    pregunta->setPlaceholderText("Por ejemplo: ¿por qué esta línea usa tres operandos?");
    QLabel* titulo = crearTituloDeTarjeta("A&sistente", pregunta, this);
    QLabel* leyenda = crearTextoSecundario("Pregunta sobre el traductor o sobre la línea del cursor.", this);

    botonPreguntar = new QPushButton("&Preguntar", this);
    botonPreguntar->setObjectName("botonPreguntar");
    botonPreguntar->setProperty("principal", true);
    botonCancelar = new QPushButton("Ca&ncelar", this);
    botonCancelar->setObjectName("botonCancelar");
    // Cancelar solo se habilita mientras hay una consulta en curso.
    botonCancelar->setEnabled(false);

    contexto = crearTextoSecundario(kTextoSinLinea, this);
    contexto->setObjectName("contextoDelAsistente");

    razonar = new QCheckBox("&Razonar antes de responder (más lento)", this);
    razonar->setObjectName("razonarAntesDeResponder");

    estado = crearTextoSecundario(
        QString("Responde con la documentación del proyecto y un modelo local en %1.")
            .arg(direccionDelServicio), this);
    estado->setObjectName("estadoDelAsistente");
    // Los mensajes de error de la red se muestran tal cual, sin interpretarlos como formato.
    estado->setTextFormat(Qt::PlainText);

    respuesta = new QPlainTextEdit(this);
    respuesta->setObjectName("respuestaDelAsistente");
    respuesta->setReadOnly(true);
    respuesta->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    respuesta->setPlaceholderText("Aquí se mostrará la respuesta, con los fragmentos de la documentación consultados.");

    auto* filaDeAcciones = new QHBoxLayout;
    filaDeAcciones->setSpacing(8);
    filaDeAcciones->addStretch();
    filaDeAcciones->addWidget(botonCancelar);
    filaDeAcciones->addWidget(botonPreguntar);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addWidget(titulo);
    layout->addWidget(leyenda);
    layout->addWidget(pregunta);
    layout->addWidget(contexto);
    layout->addWidget(razonar);
    layout->addLayout(filaDeAcciones);
    layout->addWidget(respuesta, 1);
    layout->addWidget(estado);

    connect(botonPreguntar, &QPushButton::clicked, this, &PanelAsistente::preguntar);
    connect(pregunta, &QLineEdit::returnPressed, this, &PanelAsistente::preguntar);
    connect(botonCancelar, &QPushButton::clicked, this, &PanelAsistente::cancelar);
}

void PanelAsistente::cargarDocumentacion(const std::filesystem::path& raizDelProyecto) {
    try {
        recuperador.emplace(cargarBaseDeConocimiento(raizDelProyecto));
    } catch (const std::exception& error) {
        // Sin documentacion no hay con que responder; el resto de la ventana no depende de ella.
        pregunta->setEnabled(false);
        botonPreguntar->setEnabled(false);
        estado->setText(QString("El asistente no está disponible: no se pudo leer la documentación (%1). "
                                "Indica la carpeta del proyecto con --docs al iniciar la ventana.")
            .arg(QString::fromStdString(error.what())));
    }
}

void PanelAsistente::fijarLineaSeleccionada(const ResultadoTraduccion& resultado, int lineaX86) {
    descripcionDeLaLinea = describirLineaTraducida(resultado, lineaX86);
    if (descripcionDeLaLinea.empty()) {
        lineaSeleccionada = 0;
        contexto->setText(kTextoSinLinea);
        return;
    }
    lineaSeleccionada = lineaX86;
    contexto->setText(QString("La pregunta se referirá a la línea %1 del programa.").arg(lineaX86));
}

void PanelAsistente::preguntar() {
    QString textoDeLaPregunta = pregunta->text().trimmed();
    // Con una consulta en curso el boton esta deshabilitado, pero Intro en el campo llega igual.
    if (textoDeLaPregunta.isEmpty() || !botonPreguntar->isEnabled()) {
        return;
    }

    consultaEnCurso = prepararConsulta(*recuperador, textoDeLaPregunta.toStdString(), descripcionDeLaLinea);
    lineaDeLaConsultaEnCurso = lineaSeleccionada;
    consultaConRazonamiento = razonar->isChecked();
    respuesta->clear();

    if (!consultaEnCurso.hayMaterial) {
        respuesta->setPlainText(QString::fromStdString(kRespuestaSinCobertura));
        terminarConsulta("Respondido sin consultar al modelo: ninguna palabra de la pregunta aparece "
                         "en la documentación.");
        return;
    }

    botonPreguntar->setEnabled(false);
    botonCancelar->setEnabled(true);
    canceladaPorElUsuario = false;
    comprobarServicio();
}

void PanelAsistente::cancelar() {
    if (solicitudEnCurso == nullptr) {
        return;
    }
    // Al cerrar la conexion, el servicio deja de generar. La solicitud termina enseguida y
    // quien la atiende informa de la cancelacion.
    canceladaPorElUsuario = true;
    solicitudEnCurso->abort();
}

void PanelAsistente::comprobarServicio() {
    estado->setText("Comprobando el servicio del modelo…");
    QNetworkRequest solicitud(QUrl("http://" + direccionDelServicio + "/health"));
    solicitud.setTransferTimeout(kTiempoMaximoDeComprobacionMs);
    QNetworkReply* respuestaHttp = red->get(solicitud);
    solicitudEnCurso = respuestaHttp;
    connect(respuestaHttp, &QNetworkReply::finished, this, [this, respuestaHttp]() {
        atenderEstadoDelServicio(respuestaHttp);
    });
}

void PanelAsistente::atenderEstadoDelServicio(QNetworkReply* respuestaHttp) {
    respuestaHttp->deleteLater();
    if (canceladaPorElUsuario) {
        fallarConsulta("Consulta cancelada.");
        return;
    }
    int codigoHttp = respuestaHttp->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    // llama-server contesta 503 mientras carga el modelo, y 200 cuando ya puede responder.
    if (codigoHttp == 503) {
        fallarConsulta("El modelo todavía se está cargando. Vuelve a preguntar en unos segundos.");
        return;
    }
    if (codigoHttp != 200) {
        fallarConsulta(QString("El asistente no está disponible: no responde ningún servicio del modelo en %1. "
                               "Inicia llama-server y vuelve a preguntar. La traducción no depende de él.")
            .arg(direccionDelServicio));
        return;
    }
    enviarConsulta();
}

void PanelAsistente::enviarConsulta() {
    estado->setText("Consultando al modelo local…");
    bytesSinProcesar.clear();
    textoDelModelo.clear();
    caracteresMostrados = 0;
    recibioRazonamiento = false;

    QNetworkRequest solicitud(QUrl("http://" + direccionDelServicio + "/v1/chat/completions"));
    solicitud.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    // Limite de inactividad: se cuenta desde lo ultimo que envio el servicio, no desde el envio de la consulta.
    solicitud.setTransferTimeout(tiempoMaximoSinRespuestaMs);
    QNetworkReply* respuestaHttp = red->post(solicitud,
        componerCuerpoDeLaConsulta(consultaEnCurso.consulta, consultaConRazonamiento));
    solicitudEnCurso = respuestaHttp;
    connect(respuestaHttp, &QNetworkReply::readyRead, this, [this, respuestaHttp]() {
        leerParteDeLaRespuesta(respuestaHttp);
    });
    connect(respuestaHttp, &QNetworkReply::finished, this, [this, respuestaHttp]() {
        atenderFinDeLaRespuesta(respuestaHttp);
    });
}

void PanelAsistente::leerParteDeLaRespuesta(QNetworkReply* respuestaHttp) {
    bytesSinProcesar += respuestaHttp->readAll();

    // Cada evento ocupa una linea. La ultima puede haber llegado incompleta: espera a la lectura siguiente.
    qsizetype finDeLinea = bytesSinProcesar.indexOf('\n');
    while (finDeLinea >= 0) {
        procesarEvento(bytesSinProcesar.left(finDeLinea));
        bytesSinProcesar.remove(0, finDeLinea + 1);
        finDeLinea = bytesSinProcesar.indexOf('\n');
    }
    mostrarTextoRecibido();
}

void PanelAsistente::procesarEvento(const QByteArray& linea) {
    QJsonObject novedad = extraerNovedadDelEvento(linea);
    textoDelModelo += novedad["content"].toString();
    // El razonamiento no se muestra: solo se avisa de que el modelo esta en ello.
    if (!recibioRazonamiento && !novedad["reasoning_content"].toString().isEmpty()) {
        recibioRazonamiento = true;
        estado->setText("El modelo local está razonando antes de responder…");
    }
}

void PanelAsistente::mostrarTextoRecibido() {
    // Los espacios y saltos de linea de los extremos no se muestran hasta que les sigue mas texto.
    QString textoVisible = textoDelModelo.trimmed();
    if (textoVisible.size() <= caracteresMostrados) {
        return;
    }
    estado->setText("El modelo local está respondiendo…");
    respuesta->moveCursor(QTextCursor::End);
    respuesta->insertPlainText(textoVisible.mid(caracteresMostrados));
    caracteresMostrados = textoVisible.size();
}

void PanelAsistente::atenderFinDeLaRespuesta(QNetworkReply* respuestaHttp) {
    respuestaHttp->deleteLater();
    if (canceladaPorElUsuario) {
        fallarConsulta("Consulta cancelada.");
        return;
    }

    // Al vencer el limite de inactividad, Qt cancela la solicitud.
    if (respuestaHttp->error() == QNetworkReply::OperationCanceledError ||
        respuestaHttp->error() == QNetworkReply::TimeoutError) {
        fallarConsulta(QString("El servicio pasó más de %1 segundos sin enviar nada y la consulta se canceló.")
            .arg(tiempoMaximoSinRespuestaMs / 1000));
        return;
    }
    if (respuestaHttp->error() != QNetworkReply::NoError) {
        fallarConsulta("La consulta al servicio del modelo falló: " + respuestaHttp->errorString());
        return;
    }

    // Puede quedar una ultima parte sin leer, y un ultimo evento sin salto de linea final.
    leerParteDeLaRespuesta(respuestaHttp);
    procesarEvento(bytesSinProcesar);
    mostrarTextoRecibido();
    if (caracteresMostrados == 0 && recibioRazonamiento) {
        fallarConsulta("El modelo agotó el límite de salida razonando y no llegó a responder. "
                       "Pregunta de nuevo sin razonamiento.");
        return;
    }
    if (caracteresMostrados == 0) {
        fallarConsulta("El servicio contestó, pero no con una respuesta del modelo.");
        return;
    }

    // El material se añade al documento sin mover la vista: el principio de la respuesta sigue a la vista.
    QTextCursor finalDelDocumento(respuesta->document());
    finalDelDocumento.movePosition(QTextCursor::End);
    finalDelDocumento.insertText("\n\n" + describirMaterialEnviado(consultaEnCurso, lineaDeLaConsultaEnCurso));
    terminarConsulta("Respuesta del modelo local. Puede contener errores: compárala con la documentación citada.");
}

void PanelAsistente::terminarConsulta(const QString& textoDeEstado) {
    estado->setText(textoDeEstado);
    solicitudEnCurso = nullptr;
    botonPreguntar->setEnabled(true);
    botonCancelar->setEnabled(false);
}

void PanelAsistente::fallarConsulta(const QString& textoDeEstado) {
    respuesta->clear();
    terminarConsulta(textoDeEstado);
}
