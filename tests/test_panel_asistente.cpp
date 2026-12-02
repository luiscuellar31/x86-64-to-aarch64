#include "ayuda_pruebas_graficas.hpp"
#include "compositor_consulta.hpp"
#include "estilo_visual.hpp"
#include "panel_asistente.hpp"
#include "traductor.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <memory>

static const std::filesystem::path kRaizDelProyecto = RAIZ_PROYECTO;

// Servicio falso en 127.0.0.1: contesta como llama-server lo justo para probar el panel sin modelo.
class ServicioFalso {
public:
    int codigoDeSalud = 200;
    int codigoDeLaConsulta = 200;
    // Lo que se contesta a una consulta atendida con exito: una serie de eventos, uno por linea.
    QByteArray flujoDeLaRespuesta;
    // El flujo se envia en trozos de este tamaño, con esta pausa entre ellos. Con 0 bytes va de una vez.
    int bytesPorTrozo = 0;
    int pausaEntreTrozosMs = 0;
    // Con false, la consulta se recibe pero nunca se contesta.
    bool contestaLaConsulta = true;
    // Si no esta vacia, la consulta se contesta con una redireccion a esta direccion.
    QByteArray redireccionDeLaConsulta;

    // Lo que el panel pidio, en orden: "GET /health" o "POST /v1/chat/completions".
    QList<QByteArray> solicitudesRecibidas;
    QByteArray ultimaConsultaRecibida;

    ServicioFalso() {
        assert(servidor.listen(QHostAddress::LocalHost, 0));
        QObject::connect(&servidor, &QTcpServer::newConnection, [this]() {
            aceptarConexion();
        });
    }

    int puerto() const {
        return servidor.serverPort();
    }

    // Texto del modelo en la forma en que lo entrega el servicio: un evento por cada pocas letras,
    // como si fueran los tokens que el modelo va generando. El razonamiento, si lo hay, va antes.
    void responderConElTexto(const QString& textoDelModelo, const QString& razonamiento = QString()) {
        flujoDeLaRespuesta = evento("role", "assistant");
        for (qsizetype inicio = 0; inicio < razonamiento.size(); inicio += 7) {
            flujoDeLaRespuesta += evento("reasoning_content", razonamiento.mid(inicio, 7));
        }
        for (qsizetype inicio = 0; inicio < textoDelModelo.size(); inicio += 7) {
            flujoDeLaRespuesta += evento("content", textoDelModelo.mid(inicio, 7));
        }
        flujoDeLaRespuesta += "data: {\"choices\":[{\"finish_reason\":\"stop\",\"index\":0,\"delta\":{}}]}\n\n";
        flujoDeLaRespuesta += "data: [DONE]\n\n";
    }

private:
    QTcpServer servidor;

    static QByteArray evento(const QString& campo, const QString& valor) {
        QJsonObject novedad;
        novedad[campo] = valor;
        QJsonObject opcion;
        opcion["index"] = 0;
        opcion["delta"] = novedad;
        QJsonArray opciones;
        opciones.append(opcion);
        QJsonObject contenido;
        contenido["choices"] = opciones;
        return "data: " + QJsonDocument(contenido).toJson(QJsonDocument::Compact) + "\n\n";
    }

    void aceptarConexion() {
        QTcpSocket* conexion = servidor.nextPendingConnection();
        auto recibido = std::make_shared<QByteArray>();
        auto atendida = std::make_shared<bool>(false);
        QObject::connect(conexion, &QTcpSocket::readyRead, [this, conexion, recibido, atendida]() {
            recibido->append(conexion->readAll());
            if (!*atendida && solicitudCompleta(*recibido)) {
                *atendida = true;
                atenderSolicitud(conexion, *recibido);
            }
        });
        QObject::connect(conexion, &QTcpSocket::disconnected, conexion, &QTcpSocket::deleteLater);
    }

    static int finDeLasCabeceras(const QByteArray& solicitud) {
        return static_cast<int>(solicitud.indexOf("\r\n\r\n"));
    }

    static bool solicitudCompleta(const QByteArray& solicitud) {
        int finDeCabeceras = finDeLasCabeceras(solicitud);
        if (finDeCabeceras < 0) {
            return false;
        }
        int longitudDelCuerpo = 0;
        for (const QByteArray& cabecera : solicitud.left(finDeCabeceras).split('\n')) {
            if (cabecera.toLower().startsWith("content-length:")) {
                longitudDelCuerpo = cabecera.mid(15).trimmed().toInt();
            }
        }
        return solicitud.size() >= finDeCabeceras + 4 + longitudDelCuerpo;
    }

    void atenderSolicitud(QTcpSocket* conexion, const QByteArray& solicitud) {
        QList<QByteArray> primeraLinea = solicitud.left(solicitud.indexOf("\r\n")).split(' ');
        assert(primeraLinea.size() == 3);
        QByteArray metodoYRuta = primeraLinea[0] + " " + primeraLinea[1];
        solicitudesRecibidas.append(metodoYRuta);

        if (metodoYRuta == "GET /health") {
            responder(conexion, codigoDeSalud, "{\"status\":\"ok\"}");
            return;
        }
        assert(metodoYRuta == "POST /v1/chat/completions");
        ultimaConsultaRecibida = solicitud.mid(finDeLasCabeceras(solicitud) + 4);
        if (!contestaLaConsulta) {
            return;
        }
        if (!redireccionDeLaConsulta.isEmpty()) {
            // 307 pide repetir la misma solicitud, con su cuerpo, en otra direccion.
            responder(conexion, 307, "", "Location: " + redireccionDeLaConsulta + "\r\n");
            return;
        }
        if (codigoDeLaConsulta != 200) {
            responder(conexion, codigoDeLaConsulta, "{\"error\":{\"message\":\"fallo de prueba\"}}");
            return;
        }
        conexion->write("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\n");
        enviarElResto(conexion, std::make_shared<QByteArray>(flujoDeLaRespuesta));
    }

    // Envia un trozo del flujo y, tras la pausa, el siguiente. Al terminar cierra la conexion.
    void enviarElResto(const QPointer<QTcpSocket>& conexion, const std::shared_ptr<QByteArray>& pendiente) {
        // El panel puede haber cerrado la conexion a mitad del flujo.
        if (conexion.isNull()) {
            return;
        }
        if (pendiente->isEmpty()) {
            conexion->disconnectFromHost();
            return;
        }
        qsizetype bytesDelTrozo = pendiente->size();
        if (bytesPorTrozo > 0 && bytesPorTrozo < bytesDelTrozo) {
            bytesDelTrozo = bytesPorTrozo;
        }
        conexion->write(pendiente->left(bytesDelTrozo));
        conexion->flush();
        pendiente->remove(0, bytesDelTrozo);
        QTimer::singleShot(pausaEntreTrozosMs, &servidor, [this, conexion, pendiente]() {
            enviarElResto(conexion, pendiente);
        });
    }

    static void responder(QTcpSocket* conexion, int codigoHttp, const QByteArray& cuerpo,
                          const QByteArray& cabeceraAdicional = QByteArray()) {
        QByteArray respuesta = "HTTP/1.1 " + QByteArray::number(codigoHttp) + " Respuesta\r\n"
            "Content-Type: application/json\r\n"
            "Content-Length: " + QByteArray::number(cuerpo.size()) + "\r\n" +
            cabeceraAdicional +
            "Connection: close\r\n\r\n" + cuerpo;
        conexion->write(respuesta);
        conexion->disconnectFromHost();
    }
};

// Controles de un panel, localizados por su nombre.
struct ControlesDelPanel {
    QLineEdit* pregunta;
    QPushButton* botonPreguntar;
    QPushButton* botonCancelar;
    QCheckBox* razonar;
    QLabel* contexto;
    QLabel* estado;
    QLabel* preguntaEnviada;
    QLabel* contextoEnviado;
    QLabel* respuesta;
    QLabel* fuentes;

    explicit ControlesDelPanel(PanelAsistente& panel) {
        pregunta = panel.findChild<QLineEdit*>("preguntaAlAsistente");
        botonPreguntar = panel.findChild<QPushButton*>("botonPreguntar");
        botonCancelar = panel.findChild<QPushButton*>("botonCancelar");
        razonar = panel.findChild<QCheckBox*>("razonarAntesDeResponder");
        contexto = panel.findChild<QLabel*>("contextoDelAsistente");
        estado = panel.findChild<QLabel*>("estadoDelAsistente");
        preguntaEnviada = panel.findChild<QLabel*>("preguntaEnviada");
        contextoEnviado = panel.findChild<QLabel*>("contextoEnviado");
        respuesta = panel.findChild<QLabel*>("respuestaDelAsistente");
        fuentes = panel.findChild<QLabel*>("fuentesDeLaRespuesta");
        assert(pregunta && botonPreguntar && botonCancelar && razonar && contexto && estado);
        assert(preguntaEnviada && contextoEnviado && respuesta && fuentes);
    }

    // Escribe la pregunta y la envia, sin esperar a la respuesta.
    void preguntar(const QString& textoDeLaPregunta) {
        pregunta->setText(textoDeLaPregunta);
        botonPreguntar->click();
    }

    // Escribe la pregunta, la envia y espera a que el panel termine de atenderla.
    void preguntarYEsperar(const QString& textoDeLaPregunta) {
        preguntar(textoDeLaPregunta);
        assert(esperarHasta([this]() { return botonPreguntar->isEnabled(); }));
    }
};

static QString mensajeDeUsuario(const QByteArray& consultaRecibida) {
    QJsonArray mensajes = QJsonDocument::fromJson(consultaRecibida).object()["messages"].toArray();
    assert(mensajes.size() == 2);
    assert(mensajes[0].toObject()["role"].toString() == "system");
    assert(mensajes[1].toObject()["role"].toString() == "user");
    return mensajes[1].toObject()["content"].toString();
}

void probarPreguntaConRespuesta() {
    std::cout << "[Test] Probando una pregunta que el modelo responde...\n";
    ServicioFalso servicio;
    servicio.responderConElTexto("Cada push reserva 16 bytes en AArch64.\nFuentes: [1]");
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 5000);
    ControlesDelPanel controles(panel);
    // Antes de preguntar, la conversacion solo presenta al asistente.
    assert(controles.respuesta->text().isEmpty() && controles.preguntaEnviada->isHidden());
    assert(!controles.botonCancelar->isEnabled() && controles.botonCancelar->isHidden());
    assert(!controles.botonPreguntar->isHidden());
    assert(controles.estado->text().contains(QString("127.0.0.1:%1").arg(servicio.puerto())));

    controles.preguntar("¿Cuánto espacio reserva un push?");
    // La pregunta pasa a la conversacion y el campo queda libre para la siguiente.
    assert(controles.preguntaEnviada->text() == "¿Cuánto espacio reserva un push?");
    assert(!controles.preguntaEnviada->isHidden() && controles.pregunta->text().isEmpty());
    assert(controles.contextoEnviado->isHidden());
    // Mientras se espera al modelo no se admite otra pregunta, y en su lugar se ofrece cancelar.
    assert(!controles.botonPreguntar->isEnabled() && controles.botonPreguntar->isHidden());
    assert(controles.botonCancelar->isEnabled() && !controles.botonCancelar->isHidden());
    assert(esperarHasta([&controles]() { return controles.botonPreguntar->isEnabled(); }));
    assert(!controles.botonCancelar->isEnabled() && controles.botonCancelar->isHidden());
    assert(!controles.botonPreguntar->isHidden());

    // Primero se comprueba que el servicio esta listo y despues se envia la consulta.
    assert((servicio.solicitudesRecibidas == QList<QByteArray>{"GET /health", "POST /v1/chat/completions"}));

    // La consulta lleva las instrucciones fijas, los fragmentos y la pregunta, y pide no razonar.
    QJsonObject consulta = QJsonDocument::fromJson(servicio.ultimaConsultaRecibida).object();
    QString instrucciones = consulta["messages"].toArray()[0].toObject()["content"].toString();
    assert(instrucciones.contains(QString::fromStdString(kRespuestaSinCobertura)));
    QString mensaje = mensajeDeUsuario(servicio.ultimaConsultaRecibida);
    assert(mensaje.contains("FRAGMENTOS DE LA DOCUMENTACIÓN") && mensaje.contains("[5] docs/"));
    assert(mensaje.contains("LÍNEA SELECCIONADA\n\n(ninguna)"));
    assert(mensaje.contains("¿Cuánto espacio reserva un push?"));
    assert(consulta["chat_template_kwargs"].toObject()["enable_thinking"].isBool());
    assert(!consulta["chat_template_kwargs"].toObject()["enable_thinking"].toBool());
    assert(!consulta.contains("thinking_budget_tokens"));
    assert(consulta["temperature"].toInt(-1) == 0);
    assert(consulta["stream"].toBool());

    // La respuesta es el texto del modelo. Debajo, aparte, la lista numerada de los fragmentos
    // que recibio, con el archivo y el titulo de la seccion de cada uno.
    assert(controles.respuesta->text() == "Cada push reserva 16 bytes en AArch64.\nFuentes: [1]");
    QString material = controles.fuentes->text();
    assert(!controles.fuentes->isHidden());
    assert(material.startsWith("Fragmentos de la documentación que recibió el modelo:\n[1] "));
    assert(material.contains("\n[5] ") && !material.contains("[6]"));
    assert(material.contains(".md · ") && !material.contains("docs/"));
    assert(!material.contains("datos de la línea"));
    assert(controles.estado->text().contains("Respuesta del modelo local"));

    // Intro en el campo pregunta igual que el boton.
    servicio.solicitudesRecibidas.clear();
    servicio.responderConElTexto("rax se representa con x0.\nFuentes: [2]");
    controles.pregunta->setText("¿Qué registro representa a rax?");
    assert(QMetaObject::invokeMethod(controles.pregunta, "returnPressed"));
    assert(esperarHasta([&controles]() { return controles.respuesta->text().startsWith("rax se"); }));
    assert(servicio.solicitudesRecibidas.size() == 2);

    // Una pregunta vacia no se envia.
    servicio.solicitudesRecibidas.clear();
    controles.preguntarYEsperar("   ");
    assert(servicio.solicitudesRecibidas.isEmpty());
    assert(controles.respuesta->text().startsWith("rax se"));
}

void probarTextoProgresivo() {
    std::cout << "[Test] Probando que la respuesta se muestra segun llega...\n";
    ServicioFalso servicio;
    // El texto tiene letras de varios bytes y saltos de linea en los extremos. Los trozos de 23 bytes
    // parten los eventos, y alguna letra, por cualquier sitio.
    servicio.responderConElTexto("\n\nLa instrucción `push` reserva dieciséis bytes en la pila de AArch64, "
                                 "y `pop` los libera después.\nFuentes: [1]\n");
    servicio.bytesPorTrozo = 23;
    servicio.pausaEntreTrozosMs = 20;
    // El limite de espera es menor que la duracion del flujo: solo vence si el servicio deja de enviar.
    const int limiteSinRespuestaMs = 400;
    assert(servicio.flujoDeLaRespuesta.size() / servicio.bytesPorTrozo * servicio.pausaEntreTrozosMs >
           2 * limiteSinRespuestaMs);
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), limiteSinRespuestaMs);
    ControlesDelPanel controles(panel);

    controles.preguntar("¿Cuánto espacio reserva un push?");

    // A media respuesta ya se ve el principio, sin los saltos de linea iniciales y sin el material.
    assert(esperarHasta([&controles]() { return controles.respuesta->text().contains("push"); }));
    QString aMedias = controles.respuesta->text();
    assert(aMedias.startsWith("La instrucci") && !aMedias.contains("Fuentes"));
    assert(controles.fuentes->isHidden());
    assert(!controles.botonPreguntar->isEnabled());
    assert(controles.estado->text().contains("está respondiendo"));

    assert(esperarHasta([&controles]() { return controles.botonPreguntar->isEnabled(); }));
    assert(controles.respuesta->text() == "La instrucción `push` reserva dieciséis bytes en la pila de AArch64, "
                                          "y `pop` los libera después.\nFuentes: [1]");
    assert(controles.fuentes->text().startsWith("Fragmentos de la documentación que recibió el modelo:\n[1] "));
    assert(controles.estado->text().contains("Respuesta del modelo local"));

    // Si el servicio enmudece a media respuesta, la consulta se cancela y el texto a medias se retira.
    servicio.bytesPorTrozo = 200;
    servicio.pausaEntreTrozosMs = 900;
    controles.preguntar("¿Cuánto espacio libera un pop?");
    assert(esperarHasta([&controles]() { return !controles.respuesta->text().isEmpty(); }));
    assert(!controles.botonPreguntar->isEnabled());
    assert(esperarHasta([&controles]() { return controles.botonPreguntar->isEnabled(); }));
    assert(controles.estado->text().contains("sin enviar nada y la consulta se canceló"));
    assert(controles.respuesta->text().isEmpty() && controles.respuesta->isHidden());
    // La pregunta sigue a la vista en la conversacion y vuelve al campo, para poder repetirla.
    assert(controles.preguntaEnviada->text() == "¿Cuánto espacio libera un pop?");
    assert(controles.pregunta->text() == "¿Cuánto espacio libera un pop?");
}

void probarCancelacion() {
    std::cout << "[Test] Probando la cancelacion de una consulta...\n";
    ServicioFalso servicio;
    servicio.contestaLaConsulta = false;
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 5000);
    ControlesDelPanel controles(panel);

    // El servicio recibe la consulta y no contesta: cancelar devuelve el panel de inmediato.
    controles.preguntar("¿Cuánto espacio reserva un push?");
    assert(esperarHasta([&servicio]() { return servicio.solicitudesRecibidas.size() == 2; }));
    assert(controles.botonCancelar->isEnabled() && !controles.botonPreguntar->isEnabled());
    controles.botonCancelar->click();
    assert(controles.botonPreguntar->isEnabled() && !controles.botonCancelar->isEnabled());
    assert(controles.estado->text() == "Consulta cancelada.");
    assert(controles.respuesta->text().isEmpty());

    // Cancelada a media respuesta, el texto ya mostrado se retira.
    servicio.contestaLaConsulta = true;
    servicio.responderConElTexto("Cada push reserva 16 bytes en la pila.\nFuentes: [1]");
    servicio.bytesPorTrozo = 200;
    servicio.pausaEntreTrozosMs = 2000;
    // La pregunta cancelada volvio al campo de escritura: basta enviarla de nuevo.
    assert(controles.pregunta->text() == "¿Cuánto espacio reserva un push?");
    controles.botonPreguntar->click();
    assert(esperarHasta([&controles]() { return !controles.respuesta->text().isEmpty(); }));
    controles.botonCancelar->click();
    assert(controles.estado->text() == "Consulta cancelada.");
    assert(controles.respuesta->text().isEmpty());
    assert(controles.botonPreguntar->isEnabled() && !controles.botonCancelar->isEnabled());

    // Tambien puede cancelarse mientras se comprueba si el servicio esta listo, y despues de
    // cancelar el panel atiende otra pregunta con normalidad.
    servicio.pausaEntreTrozosMs = 0;
    servicio.solicitudesRecibidas.clear();
    controles.preguntar("¿Cuánto espacio reserva un push?");
    controles.botonCancelar->click();
    assert(controles.estado->text() == "Consulta cancelada.");
    assert(controles.botonPreguntar->isEnabled());
    controles.preguntarYEsperar("¿Cuánto espacio reserva un push?");
    assert(controles.respuesta->text().startsWith("Cada push reserva 16 bytes en la pila."));
    assert(controles.estado->text().contains("Respuesta del modelo local"));
}

void probarRazonamientoOpcional() {
    std::cout << "[Test] Probando la respuesta con razonamiento previo...\n";
    ServicioFalso servicio;
    servicio.responderConElTexto("Cada push reserva 16 bytes.\nFuentes: [1]",
                                 "Thinking Process: the user asks about push, fragment 1 says 16 bytes.");
    servicio.bytesPorTrozo = 90;
    servicio.pausaEntreTrozosMs = 15;
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 5000);
    ControlesDelPanel controles(panel);
    // Sin marcar la casilla, el modelo responde sin razonar.
    assert(!controles.razonar->isChecked());

    controles.razonar->setChecked(true);
    controles.preguntar("¿Cuánto espacio reserva un push?");

    // Mientras razona, el panel lo indica y todavia no muestra nada.
    assert(esperarHasta([&controles]() { return controles.estado->text().contains("razonando"); }));
    assert(controles.respuesta->text().isEmpty());
    assert(esperarHasta([&controles]() { return controles.botonPreguntar->isEnabled(); }));

    // La consulta pide razonar con una cota, y el razonamiento no forma parte de la respuesta.
    QJsonObject consulta = QJsonDocument::fromJson(servicio.ultimaConsultaRecibida).object();
    assert(consulta["chat_template_kwargs"].toObject()["enable_thinking"].toBool());
    assert(consulta["thinking_budget_tokens"].toInt() == kTokensDeRazonamiento);
    assert(controles.respuesta->text() == "Cada push reserva 16 bytes.\nFuentes: [1]");
    assert(controles.fuentes->text().startsWith("Fragmentos") && !controles.fuentes->text().contains("Thinking"));
    assert(controles.estado->text().contains("Respuesta del modelo local"));

    // Si el modelo gasta todo el limite de salida razonando, no hay respuesta que mostrar.
    servicio.responderConElTexto("", "Thinking Process: this goes on and on without reaching an answer.");
    controles.preguntarYEsperar("¿Cuánto espacio reserva un push?");
    assert(controles.estado->text().contains("agotó el límite de salida razonando"));
    assert(controles.respuesta->text().isEmpty());

    // Ese aviso no se arrastra a la consulta siguiente, que falla por otro motivo.
    servicio.flujoDeLaRespuesta = "{\"sin\":\"eventos\"}";
    controles.preguntarYEsperar("¿Cuánto espacio reserva un push?");
    assert(controles.estado->text().contains("no con una respuesta del modelo"));

    // Al desmarcar la casilla, la consulta vuelve a pedir que no razone.
    controles.razonar->setChecked(false);
    servicio.responderConElTexto("Cada push reserva 16 bytes.\nFuentes: [1]");
    controles.preguntarYEsperar("¿Cuánto espacio reserva un push?");
    consulta = QJsonDocument::fromJson(servicio.ultimaConsultaRecibida).object();
    assert(!consulta["chat_template_kwargs"].toObject()["enable_thinking"].toBool());
    assert(!consulta.contains("thinking_budget_tokens"));
}

void probarPreguntaSobreUnaLinea() {
    std::cout << "[Test] Probando una pregunta sobre la linea seleccionada...\n";
    ServicioFalso servicio;
    servicio.responderConElTexto("AArch64 nombra el destino y los dos operandos.\nFuentes: [1]");
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 5000);
    ControlesDelPanel controles(panel);
    assert(controles.contexto->text().contains("Pregunta general"));

    ResultadoTraduccion resultado = Traductor::traducir("; suma\nadd rax, rbx\nret\n");
    assert(resultado.esExitoso());
    panel.fijarLineaSeleccionada(resultado, 2);
    assert(controles.contexto->text().contains("línea 2"));

    // La pregunta no nombra nada: lo que la hace respondible son los datos de la linea.
    controles.preguntarYEsperar("¿Y esto por qué?");
    QString mensaje = mensajeDeUsuario(servicio.ultimaConsultaRecibida);
    assert(mensaje.contains("Instrucción x86-64 de la línea 2:\nadd rax, rbx"));
    assert(mensaje.contains("Regla aplicada: ARITH_ADD_REG"));
    assert(mensaje.contains("add x0, x0, x19"));
    assert(controles.fuentes->text().contains("También recibió los datos de la línea 2 del programa."));
    // El globo de la pregunta dice a que linea se referia.
    assert(!controles.contextoEnviado->isHidden() && controles.contextoEnviado->text().contains("línea 2"));

    // Un comentario no tiene nada que describir: la pregunta vuelve a ser general.
    panel.fijarLineaSeleccionada(resultado, 1);
    assert(controles.contexto->text().contains("Pregunta general"));
    controles.preguntarYEsperar("¿Cómo se traduce ret?");
    assert(mensajeDeUsuario(servicio.ultimaConsultaRecibida).contains("LÍNEA SELECCIONADA\n\n(ninguna)"));
    assert(!controles.fuentes->text().contains("datos de la línea"));
    assert(controles.contextoEnviado->isHidden());

    // Una linea rechazada lleva su diagnostico. La respuesta conserva la linea por la que se
    // pregunto aunque el cursor se mueva mientras el modelo responde.
    ResultadoTraduccion rechazado = Traductor::traducir("mov eax, 1\nret\n");
    assert(!rechazado.esExitoso());
    panel.fijarLineaSeleccionada(rechazado, 1);
    controles.preguntar("¿Por qué se rechaza?");
    panel.fijarLineaSeleccionada(rechazado, 2);
    assert(esperarHasta([&controles]() { return controles.botonPreguntar->isEnabled(); }));
    assert(mensajeDeUsuario(servicio.ultimaConsultaRecibida).contains("[E021]"));
    assert(controles.fuentes->text().contains("datos de la línea 1 del programa"));
    assert(controles.contextoEnviado->text().contains("línea 1"));
}

void probarPreguntaSinMaterial() {
    std::cout << "[Test] Probando una pregunta que la documentacion no cubre...\n";
    ServicioFalso servicio;
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 5000);
    ControlesDelPanel controles(panel);

    // Ninguna palabra de la pregunta aparece en la base: se declina sin consultar al modelo.
    controles.preguntarYEsperar("¿Quién ganó el mundial?");
    assert(controles.respuesta->text() == QString::fromStdString(kRespuestaSinCobertura));
    assert(controles.preguntaEnviada->text() == "¿Quién ganó el mundial?" && controles.fuentes->isHidden());
    assert(controles.estado->text().contains("sin consultar al modelo"));
    assert(servicio.solicitudesRecibidas.isEmpty());
}

void probarFallosDelServicio() {
    std::cout << "[Test] Probando los fallos del servicio del modelo...\n";
    ServicioFalso servicio;
    servicio.responderConElTexto("Una respuesta anterior.\nFuentes: [1]");
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 5000);
    ControlesDelPanel controles(panel);
    controles.preguntarYEsperar("¿Cómo se traduce push?");
    assert(controles.respuesta->text().startsWith("Una respuesta anterior."));

    // Mientras el modelo se carga, el panel lo dice y no envia la consulta. La respuesta
    // anterior se retira: ya no corresponde a la pregunta escrita.
    servicio.solicitudesRecibidas.clear();
    servicio.codigoDeSalud = 503;
    controles.preguntarYEsperar("¿Cómo se traduce pop?");
    assert(controles.estado->text().contains("todavía se está cargando"));
    assert((servicio.solicitudesRecibidas == QList<QByteArray>{"GET /health"}));
    assert(controles.respuesta->text().isEmpty() && controles.fuentes->text().isEmpty());
    assert(controles.respuesta->isHidden() && controles.fuentes->isHidden());

    // El servicio falla al atender la consulta.
    servicio.codigoDeSalud = 200;
    servicio.codigoDeLaConsulta = 500;
    controles.preguntarYEsperar("¿Cómo se traduce pop?");
    assert(controles.estado->text().contains("La consulta al servicio del modelo falló"));
    assert(controles.respuesta->text().isEmpty());

    // El servicio contesta algo que no es una respuesta del modelo.
    servicio.codigoDeLaConsulta = 200;
    servicio.flujoDeLaRespuesta = "{\"sin\":\"eventos\"}";
    controles.preguntarYEsperar("¿Cómo se traduce pop?");
    assert(controles.estado->text().contains("no con una respuesta del modelo"));
    assert(controles.respuesta->text().isEmpty());

    // Tras los fallos, el panel sigue atendiendo preguntas.
    servicio.responderConElTexto("pop libera 16 bytes.\nFuentes: [1]");
    controles.preguntarYEsperar("¿Cómo se traduce pop?");
    assert(controles.respuesta->text().startsWith("pop libera 16 bytes."));
}

void probarQueLaConsultaNoSigueRedirecciones() {
    std::cout << "[Test] Probando que la consulta no sale del servicio configurado...\n";
    ServicioFalso otroDestino;
    otroDestino.responderConElTexto("Respuesta de otro destino.\nFuentes: [1]");
    ServicioFalso servicio;
    servicio.redireccionDeLaConsulta =
        "http://127.0.0.1:" + QByteArray::number(otroDestino.puerto()) + "/v1/chat/completions";
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 5000);
    ControlesDelPanel controles(panel);

    // Un servicio que redirige podria llevar la pregunta y los fragmentos a otra direccion.
    controles.preguntarYEsperar("¿Cómo se traduce push?");
    assert(servicio.solicitudesRecibidas.size() == 2);
    assert(otroDestino.solicitudesRecibidas.isEmpty());
    assert(controles.estado->text().contains("no con una respuesta del modelo"));
    assert(controles.respuesta->text().isEmpty());
}

void probarServicioApagado() {
    std::cout << "[Test] Probando el panel sin servicio del modelo...\n";
    int puerto = puertoSinServicio();
    PanelAsistente panel(kRaizDelProyecto, puerto, 5000);
    ControlesDelPanel controles(panel);

    controles.preguntarYEsperar("¿Cómo se traduce push?");
    assert(controles.estado->text().contains("El asistente no está disponible"));
    assert(controles.estado->text().contains(QString("127.0.0.1:%1").arg(puerto)));
    assert(controles.respuesta->text().isEmpty());
}

void probarRespuestaQueTardaDemasiado() {
    std::cout << "[Test] Probando una respuesta que tarda demasiado...\n";
    ServicioFalso servicio;
    servicio.contestaLaConsulta = false;
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 1000);
    ControlesDelPanel controles(panel);

    controles.preguntarYEsperar("¿Cómo se traduce push?");
    assert(servicio.solicitudesRecibidas.size() == 2);
    assert(controles.estado->text().contains("más de 1 segundos sin enviar nada y la consulta se canceló"));
    assert(controles.respuesta->text().isEmpty());
}

void probarDocumentacionIlegible() {
    std::cout << "[Test] Probando el panel sin documentacion...\n";
    PanelAsistente panel(kRaizDelProyecto / "carpeta_que_no_existe", puertoSinServicio(), 5000);
    ControlesDelPanel controles(panel);

    assert(controles.estado->text().contains("no se pudo leer la documentación"));
    assert(controles.estado->text().contains("--docs"));
    assert(!controles.pregunta->isEnabled() && !controles.botonPreguntar->isEnabled());
}

int main(int argc, char* argv[]) {
    QApplication aplicacion(argc, argv);
    aplicarEstiloVisual(aplicacion);
    std::cout << "=== Pruebas del panel del asistente, con un servicio falso ===\n";
    probarPreguntaConRespuesta();
    probarTextoProgresivo();
    probarCancelacion();
    probarRazonamientoOpcional();
    probarPreguntaSobreUnaLinea();
    probarPreguntaSinMaterial();
    probarFallosDelServicio();
    probarQueLaConsultaNoSigueRedirecciones();
    probarServicioApagado();
    probarRespuestaQueTardaDemasiado();
    probarDocumentacionIlegible();
    std::cout << "Todas las pruebas del panel del asistente pasaron con exito.\n";
    return 0;
}
