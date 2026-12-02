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
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QUrl>
#include <QVBoxLayout>
#include <exception>

// El servicio contesta enseguida si esta en marcha: basta una espera corta para saberlo.
static const int kTiempoMaximoDeComprobacionMs = 3000;
// Mismo limite de salida con el que se midio el modelo.
static const int kMaximoDeTokens = 2048;

static const char* kTextoSinLinea = "Pregunta general, sin línea seleccionada.";

// Espacio a la derecha de la conversacion, junto a su barra de desplazamiento.
static const int kMargenDeLaConversacion = 6;
// Relleno horizontal del globo de la pregunta: el de la hoja de estilo, por los dos lados.
static const int kRellenoDelGlobo = 22;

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

// Texto de la conversacion: se muestra tal cual, sin interpretarlo como formato, y puede
// seleccionarse para copiarlo.
static QLabel* crearTextoDeConversacion(QWidget* padre) {
    auto* texto = new QLabel(padre);
    texto->setTextFormat(Qt::PlainText);
    texto->setWordWrap(true);
    texto->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return texto;
}

void PanelAsistente::crearControles() {
    pregunta = new QLineEdit(this);
    pregunta->setObjectName("preguntaAlAsistente");
    pregunta->setPlaceholderText("Escribe tu pregunta");
    QLabel* titulo = crearTituloDeZona("A&sistente", pregunta, this);

    // La pregunta enviada va en un globo a la derecha; la respuesta, a la izquierda y sin globo.
    auto* contenido = new QWidget(this);
    contenido->setObjectName("conversacionDelAsistente");
    preguntaEnviada = crearTextoDeConversacion(contenido);
    preguntaEnviada->setObjectName("preguntaEnviada");
    contextoEnviado = crearTextoSecundario(QString(), contenido);
    contextoEnviado->setObjectName("contextoEnviado");
    contextoEnviado->setAlignment(Qt::AlignRight);
    respuesta = crearTextoDeConversacion(contenido);
    respuesta->setObjectName("respuestaDelAsistente");
    fuentes = crearTextoDeConversacion(contenido);
    fuentes->setObjectName("fuentesDeLaRespuesta");
    fuentes->setProperty("secundario", true);
    estado = crearTextoSecundario(
        QString("Pregunta sobre el traductor o sobre la línea donde está el cursor. Responde un modelo "
                "local en %1, con la documentación del proyecto.").arg(direccionDelServicio), contenido);
    estado->setObjectName("estadoDelAsistente");
    // Los mensajes de error de la red se muestran tal cual, sin interpretarlos como formato.
    estado->setTextFormat(Qt::PlainText);

    // El globo se pega a la derecha. Su ancho se fija segun el texto: con un ancho fijo, la
    // etiqueta calcula bien las lineas que necesita.
    auto* filaDeLaPregunta = new QHBoxLayout;
    filaDeLaPregunta->addStretch();
    filaDeLaPregunta->addWidget(preguntaEnviada);

    auto* intercambio = new QVBoxLayout(contenido);
    intercambio->setContentsMargins(0, 0, kMargenDeLaConversacion, 0);
    intercambio->setSpacing(6);
    intercambio->addLayout(filaDeLaPregunta);
    intercambio->addWidget(contextoEnviado);
    intercambio->addSpacing(6);
    intercambio->addWidget(respuesta);
    intercambio->addWidget(fuentes);
    intercambio->addWidget(estado);
    intercambio->addStretch();
    preguntaEnviada->hide();
    contextoEnviado->hide();
    respuesta->hide();
    fuentes->hide();

    conversacion = new QScrollArea(this);
    conversacion->setWidget(contenido);
    conversacion->setWidgetResizable(true);
    conversacion->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(conversacion->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this](int, int maximo) {
        if (siguiendoLaRespuesta) {
            conversacion->verticalScrollBar()->setValue(maximo);
        }
    });

    contexto = crearTextoSecundario(kTextoSinLinea, this);
    contexto->setObjectName("contextoDelAsistente");

    botonPreguntar = new QPushButton("&Preguntar", this);
    botonPreguntar->setObjectName("botonPreguntar");
    botonPreguntar->setProperty("principal", true);
    botonCancelar = new QPushButton("Ca&ncelar", this);
    botonCancelar->setObjectName("botonCancelar");

    razonar = new QCheckBox("&Razonar antes de responder (más lento)", this);
    razonar->setObjectName("razonarAntesDeResponder");

    auto* filaDeRedaccion = new QHBoxLayout;
    filaDeRedaccion->setSpacing(8);
    filaDeRedaccion->addWidget(pregunta, 1);
    filaDeRedaccion->addWidget(botonPreguntar);
    filaDeRedaccion->addWidget(botonCancelar);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 10, 14, 12);
    layout->setSpacing(8);
    layout->addWidget(titulo);
    layout->addWidget(conversacion, 1);
    layout->addWidget(contexto);
    layout->addLayout(filaDeRedaccion);
    layout->addWidget(razonar);

    mostrarConsultaEnCurso(false);
    connect(botonPreguntar, &QPushButton::clicked, this, &PanelAsistente::preguntar);
    connect(pregunta, &QLineEdit::returnPressed, this, &PanelAsistente::preguntar);
    connect(botonCancelar, &QPushButton::clicked, this, &PanelAsistente::cancelar);
}

void PanelAsistente::ajustarGloboDeLaPregunta() {
    int anchoDisponible = conversacion->viewport()->width() - kMargenDeLaConversacion;
    // El globo ocupa como mucho cinco sextos del ancho, para que se vea que esta a la derecha.
    int anchoMaximo = anchoDisponible * 5 / 6;
    int anchoDelTexto = preguntaEnviada->fontMetrics().horizontalAdvance(preguntaEnviada->text()) +
                        kRellenoDelGlobo + 2;
    if (anchoDelTexto > anchoMaximo) {
        anchoDelTexto = anchoMaximo;
    }
    if (anchoDelTexto < 1) {
        return;
    }
    preguntaEnviada->setFixedWidth(anchoDelTexto);
}

void PanelAsistente::resizeEvent(QResizeEvent* evento) {
    QWidget::resizeEvent(evento);
    ajustarGloboDeLaPregunta();
}

void PanelAsistente::mostrarConsultaEnCurso(bool hayConsultaEnCurso) {
    botonPreguntar->setEnabled(!hayConsultaEnCurso);
    botonPreguntar->setVisible(!hayConsultaEnCurso);
    botonCancelar->setEnabled(hayConsultaEnCurso);
    botonCancelar->setVisible(hayConsultaEnCurso);
}

void PanelAsistente::cargarDocumentacion(const std::filesystem::path& raizDelProyecto) {
    try {
        recuperador.emplace(cargarBaseDeConocimiento(raizDelProyecto));
    } catch (const std::exception& error) {
        // Sin documentacion no hay con que responder; el resto de la ventana no depende de ella.
        pregunta->setEnabled(false);
        botonPreguntar->setEnabled(false);
        razonar->setEnabled(false);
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
    contexto->setText(QString("Sobre la línea %1 del programa.").arg(lineaX86));
}

void PanelAsistente::preguntar() {
    QString textoDeLaPregunta = pregunta->text().trimmed();
    // Con una consulta en curso el boton esta deshabilitado, pero Intro en el campo llega igual.
    if (textoDeLaPregunta.isEmpty() || !botonPreguntar->isEnabled()) {
        return;
    }

    consultaEnCurso = prepararConsulta(*recuperador, textoDeLaPregunta.toStdString(), descripcionDeLaLinea);
    preguntaEnCurso = textoDeLaPregunta;
    lineaDeLaConsultaEnCurso = lineaSeleccionada;
    consultaConRazonamiento = razonar->isChecked();

    // La pregunta pasa a la conversacion y el campo queda libre para la siguiente. El
    // intercambio anterior se retira: ya no corresponde a esta pregunta.
    pregunta->clear();
    preguntaEnviada->setText(textoDeLaPregunta);
    ajustarGloboDeLaPregunta();
    preguntaEnviada->show();
    contextoEnviado->setVisible(lineaDeLaConsultaEnCurso > 0);
    contextoEnviado->setText(QString("sobre la línea %1").arg(lineaDeLaConsultaEnCurso));
    respuesta->clear();
    respuesta->hide();
    fuentes->clear();
    fuentes->hide();

    if (!consultaEnCurso.hayMaterial) {
        respuesta->setText(QString::fromStdString(kRespuestaSinCobertura));
        respuesta->show();
        terminarConsulta("Respondido sin consultar al modelo: ninguna palabra de la pregunta aparece "
                         "en la documentación.");
        return;
    }

    mostrarConsultaEnCurso(true);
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
    recibioRazonamiento = false;
    siguiendoLaRespuesta = true;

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
    if (textoVisible.size() <= respuesta->text().size()) {
        return;
    }
    estado->setText("El modelo local está respondiendo…");
    respuesta->setText(textoVisible);
    respuesta->show();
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
    if (respuesta->text().isEmpty() && recibioRazonamiento) {
        fallarConsulta("El modelo agotó el límite de salida razonando y no llegó a responder. "
                       "Pregunta de nuevo sin razonamiento.");
        return;
    }
    if (respuesta->text().isEmpty()) {
        fallarConsulta("El servicio contestó, pero no con una respuesta del modelo.");
        return;
    }

    // Los fragmentos se añaden sin mover la vista: lo ultimo que se leia de la respuesta sigue ahi.
    siguiendoLaRespuesta = false;
    fuentes->setText(describirMaterialEnviado(consultaEnCurso, lineaDeLaConsultaEnCurso).trimmed());
    fuentes->show();
    terminarConsulta("Respuesta del modelo local. Puede contener errores: compárala con la documentación citada.");
}

void PanelAsistente::terminarConsulta(const QString& textoDeEstado) {
    estado->setText(textoDeEstado);
    solicitudEnCurso = nullptr;
    siguiendoLaRespuesta = false;
    mostrarConsultaEnCurso(false);
}

void PanelAsistente::fallarConsulta(const QString& textoDeEstado) {
    respuesta->clear();
    respuesta->hide();
    if (pregunta->text().isEmpty()) {
        pregunta->setText(preguntaEnCurso);
    }
    terminarConsulta(textoDeEstado);
}
