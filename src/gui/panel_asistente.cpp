#include "panel_asistente.hpp"
#include "base_conocimiento.hpp"
#include "contexto_de_linea.hpp"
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
static QByteArray componerCuerpoDeLaConsulta(const ConsultaAlModelo& consulta) {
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
    opcionesDeLaPlantilla["enable_thinking"] = false;

    QJsonObject cuerpo;
    cuerpo["messages"] = mensajes;
    // Temperatura cero y semilla fija: la misma pregunta sobre el mismo material da la misma respuesta.
    cuerpo["temperature"] = 0;
    cuerpo["seed"] = 1;
    cuerpo["max_tokens"] = kMaximoDeTokens;
    cuerpo["chat_template_kwargs"] = opcionesDeLaPlantilla;
    return QJsonDocument(cuerpo).toJson(QJsonDocument::Compact);
}

// Texto que escribio el modelo. Vacio si el contenido no tiene la forma de una respuesta del servicio.
static QString extraerTextoDelModelo(const QByteArray& contenidoHttp) {
    QJsonArray opciones = QJsonDocument::fromJson(contenidoHttp).object()["choices"].toArray();
    if (opciones.isEmpty()) {
        return QString();
    }
    return opciones[0].toObject()["message"].toObject()["content"].toString().trimmed();
}

// Lista numerada de lo que recibio el modelo, con los mismos numeros que usa su linea de fuentes.
static QString describirMaterialEnviado(const ConsultaPreparada& consulta, int lineaDeLaConsulta) {
    QString material;
    if (!consulta.fragmentos.empty()) {
        material += "Fragmentos de la documentación que recibió el modelo:\n";
    }
    for (size_t indice = 0; indice < consulta.fragmentos.size(); ++indice) {
        const Fragmento& fragmento = consulta.fragmentos[indice].fragmento;
        material += QString("[%1] %2, sección: %3\n")
            .arg(indice + 1)
            .arg(QString::fromStdString(fragmento.documento), QString::fromStdString(fragmento.ruta));
    }
    if (lineaDeLaConsulta > 0) {
        material += QString("También recibió los datos de la línea %1 del programa.\n").arg(lineaDeLaConsulta);
    }
    return material;
}

PanelAsistente::PanelAsistente(const std::filesystem::path& raizDelProyecto, int puertoDelServicio,
                               int tiempoMaximoDeRespuestaMs, QWidget* padre)
    : QWidget(padre), tiempoMaximoDeRespuestaMs(tiempoMaximoDeRespuestaMs) {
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
    auto* etiquetaPregunta = new QLabel("A&sistente — pregunta", this);
    etiquetaPregunta->setBuddy(pregunta);

    botonPreguntar = new QPushButton("&Preguntar", this);
    botonPreguntar->setObjectName("botonPreguntar");

    contexto = new QLabel(kTextoSinLinea, this);
    contexto->setObjectName("contextoDelAsistente");
    contexto->setWordWrap(true);

    estado = new QLabel(
        QString("Responde con la documentación del proyecto y un modelo local en %1.")
            .arg(direccionDelServicio), this);
    estado->setObjectName("estadoDelAsistente");
    estado->setWordWrap(true);
    // Los mensajes de error de la red se muestran tal cual, sin interpretarlos como formato.
    estado->setTextFormat(Qt::PlainText);

    respuesta = new QPlainTextEdit(this);
    respuesta->setObjectName("respuestaDelAsistente");
    respuesta->setReadOnly(true);
    respuesta->setPlaceholderText("Aquí se mostrará la respuesta, con los fragmentos de la documentación consultados.");

    auto* filaDePregunta = new QHBoxLayout;
    filaDePregunta->addWidget(pregunta);
    filaDePregunta->addWidget(botonPreguntar);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(etiquetaPregunta);
    layout->addLayout(filaDePregunta);
    layout->addWidget(contexto);
    layout->addWidget(respuesta);
    layout->addWidget(estado);

    connect(botonPreguntar, &QPushButton::clicked, this, &PanelAsistente::preguntar);
    connect(pregunta, &QLineEdit::returnPressed, this, &PanelAsistente::preguntar);
}

void PanelAsistente::cargarDocumentacion(const std::filesystem::path& raizDelProyecto) {
    try {
        recuperador.emplace(cargarBaseDeConocimiento(raizDelProyecto));
    } catch (const std::exception& error) {
        // Sin documentacion no hay con que responder; el resto de la ventana no depende de ella.
        pregunta->setEnabled(false);
        botonPreguntar->setEnabled(false);
        estado->setText(QString("El asistente no está disponible: no se pudo leer la documentación. %1")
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
    respuesta->clear();

    if (!consultaEnCurso.hayMaterial) {
        respuesta->setPlainText(QString::fromStdString(kRespuestaSinCobertura));
        terminarConsulta("Respondido sin consultar al modelo: ninguna palabra de la pregunta aparece "
                         "en la documentación.");
        return;
    }

    botonPreguntar->setEnabled(false);
    comprobarServicio();
}

void PanelAsistente::comprobarServicio() {
    estado->setText("Comprobando el servicio del modelo…");
    QNetworkRequest solicitud(QUrl("http://" + direccionDelServicio + "/health"));
    solicitud.setTransferTimeout(kTiempoMaximoDeComprobacionMs);
    QNetworkReply* respuestaHttp = red->get(solicitud);
    connect(respuestaHttp, &QNetworkReply::finished, this, [this, respuestaHttp]() {
        atenderEstadoDelServicio(respuestaHttp);
    });
}

void PanelAsistente::atenderEstadoDelServicio(QNetworkReply* respuestaHttp) {
    respuestaHttp->deleteLater();
    int codigoHttp = respuestaHttp->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    // llama-server contesta 503 mientras carga el modelo, y 200 cuando ya puede responder.
    if (codigoHttp == 503) {
        terminarConsulta("El modelo todavía se está cargando. Vuelve a preguntar en unos segundos.");
        return;
    }
    if (codigoHttp != 200) {
        terminarConsulta(QString("El asistente no está disponible: no responde ningún servicio del modelo en %1. "
                                 "Inicia llama-server y vuelve a preguntar. La traducción no depende de él.")
            .arg(direccionDelServicio));
        return;
    }
    enviarConsulta();
}

void PanelAsistente::enviarConsulta() {
    estado->setText("Consultando al modelo local…");
    QNetworkRequest solicitud(QUrl("http://" + direccionDelServicio + "/v1/chat/completions"));
    solicitud.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    // El servicio no envia nada hasta tener la respuesta completa, asi que este limite de
    // inactividad equivale al tiempo total de espera.
    solicitud.setTransferTimeout(tiempoMaximoDeRespuestaMs);
    QNetworkReply* respuestaHttp = red->post(solicitud, componerCuerpoDeLaConsulta(consultaEnCurso.consulta));
    connect(respuestaHttp, &QNetworkReply::finished, this, [this, respuestaHttp]() {
        atenderRespuestaDelModelo(respuestaHttp);
    });
}

void PanelAsistente::atenderRespuestaDelModelo(QNetworkReply* respuestaHttp) {
    respuestaHttp->deleteLater();

    // Al vencer el limite de espera, Qt cancela la solicitud.
    if (respuestaHttp->error() == QNetworkReply::OperationCanceledError ||
        respuestaHttp->error() == QNetworkReply::TimeoutError) {
        terminarConsulta(QString("La respuesta tardó más de %1 segundos y la consulta se canceló.")
            .arg(tiempoMaximoDeRespuestaMs / 1000));
        return;
    }
    if (respuestaHttp->error() != QNetworkReply::NoError) {
        terminarConsulta("La consulta al servicio del modelo falló: " + respuestaHttp->errorString());
        return;
    }

    QString textoDelModelo = extraerTextoDelModelo(respuestaHttp->readAll());
    if (textoDelModelo.isEmpty()) {
        terminarConsulta("El servicio contestó, pero no con una respuesta del modelo.");
        return;
    }
    QString material = describirMaterialEnviado(consultaEnCurso, lineaDeLaConsultaEnCurso);
    respuesta->setPlainText(textoDelModelo + "\n\n" + material);
    terminarConsulta("Respuesta del modelo local. Puede contener errores: compárala con la documentación citada.");
}

void PanelAsistente::terminarConsulta(const QString& textoDeEstado) {
    estado->setText(textoDeEstado);
    botonPreguntar->setEnabled(true);
}
