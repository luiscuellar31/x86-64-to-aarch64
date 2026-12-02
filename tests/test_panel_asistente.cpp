#include "ayuda_pruebas_graficas.hpp"
#include "compositor_consulta.hpp"
#include "panel_asistente.hpp"
#include "traductor.hpp"
#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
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
    QByteArray cuerpoDeLaRespuesta;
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

    // Texto del modelo envuelto en la forma en que lo entrega el servicio.
    void responderConElTexto(const QString& textoDelModelo) {
        QJsonObject mensaje;
        mensaje["role"] = "assistant";
        mensaje["content"] = textoDelModelo;
        QJsonObject opcion;
        opcion["message"] = mensaje;
        QJsonArray opciones;
        opciones.append(opcion);
        QJsonObject respuesta;
        respuesta["choices"] = opciones;
        cuerpoDeLaRespuesta = QJsonDocument(respuesta).toJson(QJsonDocument::Compact);
    }

private:
    QTcpServer servidor;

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
        responder(conexion, codigoDeLaConsulta, cuerpoDeLaRespuesta);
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
    QLabel* contexto;
    QLabel* estado;
    QPlainTextEdit* respuesta;

    explicit ControlesDelPanel(PanelAsistente& panel) {
        pregunta = panel.findChild<QLineEdit*>("preguntaAlAsistente");
        botonPreguntar = panel.findChild<QPushButton*>("botonPreguntar");
        contexto = panel.findChild<QLabel*>("contextoDelAsistente");
        estado = panel.findChild<QLabel*>("estadoDelAsistente");
        respuesta = panel.findChild<QPlainTextEdit*>("respuestaDelAsistente");
        assert(pregunta && botonPreguntar && contexto && estado && respuesta);
    }

    // Escribe la pregunta, la envia y espera a que el panel termine de atenderla.
    void preguntarYEsperar(const QString& textoDeLaPregunta) {
        pregunta->setText(textoDeLaPregunta);
        botonPreguntar->click();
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
    assert(controles.respuesta->isReadOnly() && controles.respuesta->toPlainText().isEmpty());
    assert(controles.estado->text().contains(QString("127.0.0.1:%1").arg(servicio.puerto())));

    controles.pregunta->setText("¿Cuánto espacio reserva un push?");
    controles.botonPreguntar->click();
    // Mientras se espera al modelo no se admite otra pregunta.
    assert(!controles.botonPreguntar->isEnabled());
    assert(esperarHasta([&controles]() { return controles.botonPreguntar->isEnabled(); }));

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
    assert(consulta["temperature"].toInt(-1) == 0);

    // La respuesta se muestra con la lista numerada de los fragmentos que recibio el modelo.
    QString mostrado = controles.respuesta->toPlainText();
    assert(mostrado.startsWith("Cada push reserva 16 bytes en AArch64.\nFuentes: [1]"));
    assert(mostrado.contains("Fragmentos de la documentación que recibió el modelo:"));
    assert(mostrado.contains("[1] docs/") && mostrado.contains("[5] docs/") && !mostrado.contains("[6]"));
    assert(mostrado.contains(", sección: "));
    assert(!mostrado.contains("datos de la línea"));
    assert(controles.estado->text().contains("Respuesta del modelo local"));

    // Intro en el campo pregunta igual que el boton.
    servicio.solicitudesRecibidas.clear();
    servicio.responderConElTexto("rax se representa con x0.\nFuentes: [2]");
    controles.pregunta->setText("¿Qué registro representa a rax?");
    assert(QMetaObject::invokeMethod(controles.pregunta, "returnPressed"));
    assert(esperarHasta([&controles]() { return controles.respuesta->toPlainText().startsWith("rax se"); }));
    assert(servicio.solicitudesRecibidas.size() == 2);

    // Una pregunta vacia no se envia.
    servicio.solicitudesRecibidas.clear();
    controles.preguntarYEsperar("   ");
    assert(servicio.solicitudesRecibidas.isEmpty());
    assert(controles.respuesta->toPlainText().startsWith("rax se"));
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
    assert(controles.respuesta->toPlainText().contains("También recibió los datos de la línea 2 del programa."));

    // Un comentario no tiene nada que describir: la pregunta vuelve a ser general.
    panel.fijarLineaSeleccionada(resultado, 1);
    assert(controles.contexto->text().contains("Pregunta general"));
    controles.preguntarYEsperar("¿Cómo se traduce ret?");
    assert(mensajeDeUsuario(servicio.ultimaConsultaRecibida).contains("LÍNEA SELECCIONADA\n\n(ninguna)"));
    assert(!controles.respuesta->toPlainText().contains("datos de la línea"));

    // Una linea rechazada lleva su diagnostico. La respuesta conserva la linea por la que se
    // pregunto aunque el cursor se mueva mientras el modelo responde.
    ResultadoTraduccion rechazado = Traductor::traducir("mov eax, 1\nret\n");
    assert(!rechazado.esExitoso());
    panel.fijarLineaSeleccionada(rechazado, 1);
    controles.pregunta->setText("¿Por qué se rechaza?");
    controles.botonPreguntar->click();
    panel.fijarLineaSeleccionada(rechazado, 2);
    assert(esperarHasta([&controles]() { return controles.botonPreguntar->isEnabled(); }));
    assert(mensajeDeUsuario(servicio.ultimaConsultaRecibida).contains("[E021]"));
    assert(controles.respuesta->toPlainText().contains("datos de la línea 1 del programa"));
}

void probarPreguntaSinMaterial() {
    std::cout << "[Test] Probando una pregunta que la documentacion no cubre...\n";
    ServicioFalso servicio;
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 5000);
    ControlesDelPanel controles(panel);

    // Ninguna palabra de la pregunta aparece en la base: se declina sin consultar al modelo.
    controles.preguntarYEsperar("¿Quién ganó el mundial?");
    assert(controles.respuesta->toPlainText() == QString::fromStdString(kRespuestaSinCobertura));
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
    assert(controles.respuesta->toPlainText().startsWith("Una respuesta anterior."));

    // Mientras el modelo se carga, el panel lo dice y no envia la consulta. La respuesta
    // anterior se retira: ya no corresponde a la pregunta escrita.
    servicio.solicitudesRecibidas.clear();
    servicio.codigoDeSalud = 503;
    controles.preguntarYEsperar("¿Cómo se traduce pop?");
    assert(controles.estado->text().contains("todavía se está cargando"));
    assert((servicio.solicitudesRecibidas == QList<QByteArray>{"GET /health"}));
    assert(controles.respuesta->toPlainText().isEmpty());

    // El servicio falla al atender la consulta.
    servicio.codigoDeSalud = 200;
    servicio.codigoDeLaConsulta = 500;
    controles.preguntarYEsperar("¿Cómo se traduce pop?");
    assert(controles.estado->text().contains("La consulta al servicio del modelo falló"));
    assert(controles.respuesta->toPlainText().isEmpty());

    // El servicio contesta algo que no es una respuesta del modelo.
    servicio.codigoDeLaConsulta = 200;
    servicio.cuerpoDeLaRespuesta = "{\"sin\":\"opciones\"}";
    controles.preguntarYEsperar("¿Cómo se traduce pop?");
    assert(controles.estado->text().contains("no con una respuesta del modelo"));
    assert(controles.respuesta->toPlainText().isEmpty());

    // Tras los fallos, el panel sigue atendiendo preguntas.
    servicio.responderConElTexto("pop libera 16 bytes.\nFuentes: [1]");
    controles.preguntarYEsperar("¿Cómo se traduce pop?");
    assert(controles.respuesta->toPlainText().startsWith("pop libera 16 bytes."));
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
    assert(controles.respuesta->toPlainText().isEmpty());
}

void probarServicioApagado() {
    std::cout << "[Test] Probando el panel sin servicio del modelo...\n";
    int puerto = puertoSinServicio();
    PanelAsistente panel(kRaizDelProyecto, puerto, 5000);
    ControlesDelPanel controles(panel);

    controles.preguntarYEsperar("¿Cómo se traduce push?");
    assert(controles.estado->text().contains("El asistente no está disponible"));
    assert(controles.estado->text().contains(QString("127.0.0.1:%1").arg(puerto)));
    assert(controles.respuesta->toPlainText().isEmpty());
}

void probarRespuestaQueTardaDemasiado() {
    std::cout << "[Test] Probando una respuesta que tarda demasiado...\n";
    ServicioFalso servicio;
    servicio.contestaLaConsulta = false;
    PanelAsistente panel(kRaizDelProyecto, servicio.puerto(), 1000);
    ControlesDelPanel controles(panel);

    controles.preguntarYEsperar("¿Cómo se traduce push?");
    assert(servicio.solicitudesRecibidas.size() == 2);
    assert(controles.estado->text().contains("tardó más de 1 segundos y la consulta se canceló"));
    assert(controles.respuesta->toPlainText().isEmpty());
}

void probarDocumentacionIlegible() {
    std::cout << "[Test] Probando el panel sin documentacion...\n";
    PanelAsistente panel(kRaizDelProyecto / "carpeta_que_no_existe", puertoSinServicio(), 5000);
    ControlesDelPanel controles(panel);

    assert(controles.estado->text().contains("no se pudo leer la documentación"));
    assert(!controles.pregunta->isEnabled() && !controles.botonPreguntar->isEnabled());
}

int main(int argc, char* argv[]) {
    QApplication aplicacion(argc, argv);
    std::cout << "=== Pruebas del panel del asistente, con un servicio falso ===\n";
    probarPreguntaConRespuesta();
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
