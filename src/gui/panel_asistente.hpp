#ifndef PANEL_ASISTENTE_HPP
#define PANEL_ASISTENTE_HPP

#include "compositor_consulta.hpp"
#include "recuperador.hpp"
#include "resultado_traduccion.hpp"
#include <QString>
#include <QWidget>
#include <filesystem>
#include <optional>
#include <string>

class QCheckBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QPushButton;
class QScrollArea;

// Tiempo maximo que el servicio puede pasar sin enviar nada antes de que la consulta se cancele.
// Lo mas largo es la espera inicial, mientras el modelo lee la consulta: unos segundos.
inline constexpr int kTiempoMaximoSinRespuestaMs = 60000;

/**
 * @brief Panel del asistente didactico: una conversacion con un modelo local sobre el traductor.
 *
 * Arriba se ve el intercambio vigente: la pregunta enviada, la respuesta y los fragmentos de
 * la documentacion que recibio el modelo. Abajo se escribe la pregunta siguiente. Solo se
 * muestra un intercambio, porque cada pregunta se responde por separado: el modelo no recibe
 * las anteriores.
 *
 * Busca en la documentacion del proyecto los fragmentos pertinentes para la pregunta, les suma
 * los datos de la linea seleccionada y envia todo al servicio del modelo, que es un proceso
 * aparte en este mismo equipo. El panel solo se dirige a 127.0.0.1: ninguna consulta sale del
 * equipo. No interviene en la traduccion, y si el servicio no responde lo indica sin afectar
 * al resto de la ventana. Cada pregunta es independiente: no hay historial de conversacion.
 * La respuesta se muestra segun la escribe el modelo, y la consulta puede cancelarse mientras dura.
 * Por defecto el modelo responde sin razonar; puede pedirsele que razone antes, con una cota.
 */
class PanelAsistente : public QWidget {
public:
    /**
     * @param raizDelProyecto Carpeta que contiene docs/conocimiento/INDICE.md.
     * @param puertoDelServicio Puerto de 127.0.0.1 donde escucha el servicio del modelo.
     * @param tiempoMaximoSinRespuestaMs Tiempo sin recibir nada tras el cual una consulta se cancela.
     */
    PanelAsistente(const std::filesystem::path& raizDelProyecto, int puertoDelServicio,
                   int tiempoMaximoSinRespuestaMs, QWidget* padre = nullptr);

    // Linea del programa a la que se referiran las preguntas siguientes. Si la linea no tiene
    // traduccion ni diagnosticos, las preguntas se responden solo con la documentacion.
    void fijarLineaSeleccionada(const ResultadoTraduccion& resultado, int lineaX86);

protected:
    // El globo de la pregunta depende del ancho del panel.
    void resizeEvent(QResizeEvent* evento) override;

private:
    // Conversacion: el intercambio vigente, de arriba abajo.
    QScrollArea* conversacion;
    QLabel* preguntaEnviada;
    QLabel* contextoEnviado; // A que linea se referia la pregunta enviada
    QLabel* respuesta;
    QLabel* fuentes;         // Fragmentos que recibio el modelo
    QLabel* estado;

    // Redaccion de la pregunta siguiente.
    QLabel* contexto;        // A que linea se referira
    QLineEdit* pregunta;
    QPushButton* botonPreguntar;
    QPushButton* botonCancelar;
    QCheckBox* razonar;

    QNetworkAccessManager* red;

    QString direccionDelServicio; // 127.0.0.1:<puerto>
    int tiempoMaximoSinRespuestaMs;

    // Vacio si la documentacion no pudo leerse: entonces el panel no admite preguntas.
    std::optional<Recuperador> recuperador;

    std::string descripcionDeLaLinea;
    int lineaSeleccionada = 0; // 0 si la linea actual no tiene nada que describir

    // Consulta en curso y linea a la que se refiere, tal como eran al preguntar: el cursor
    // puede moverse mientras el modelo responde.
    ConsultaPreparada consultaEnCurso;
    QString preguntaEnCurso;
    int lineaDeLaConsultaEnCurso = 0;
    bool consultaConRazonamiento = false;

    // Solicitud al servicio que esta pendiente, para poder cancelarla. Nula si no hay consulta en curso.
    QNetworkReply* solicitudEnCurso = nullptr;
    bool canceladaPorElUsuario = false;

    // Respuesta de la consulta en curso, que llega por partes.
    QByteArray bytesSinProcesar; // Final de la ultima lectura, a falta del salto de linea que cierra el evento
    QString textoDelModelo;
    bool recibioRazonamiento = false;
    // Mientras llega la respuesta, la conversacion se desplaza para mostrar lo ultimo escrito.
    bool siguiendoLaRespuesta = false;

    void crearControles();
    void cargarDocumentacion(const std::filesystem::path& raizDelProyecto);

    // Pasos de una consulta, en el orden en que ocurren.
    void preguntar();
    void comprobarServicio();
    void atenderEstadoDelServicio(QNetworkReply* respuestaHttp);
    void enviarConsulta();
    void leerParteDeLaRespuesta(QNetworkReply* respuestaHttp);
    void atenderFinDeLaRespuesta(QNetworkReply* respuestaHttp);
    void cancelar();

    // Interpreta un evento del servicio: una linea "data: {...}" con el texto recien generado.
    void procesarEvento(const QByteArray& linea);
    void mostrarTextoRecibido();

    // Da al globo de la pregunta el ancho de su texto, sin pasar de una parte del panel.
    void ajustarGloboDeLaPregunta();
    // Durante una consulta solo puede cancelarse; fuera de ella, solo puede preguntarse.
    void mostrarConsultaEnCurso(bool hayConsultaEnCurso);
    // Deja el panel listo para otra pregunta y muestra como termino esta.
    void terminarConsulta(const QString& textoDeEstado);
    // Termina la consulta sin respuesta. Un texto a medias se retira: podria leerse como una
    // respuesta completa. La pregunta vuelve al campo de escritura para poder repetirla.
    void fallarConsulta(const QString& textoDeEstado);
};

#endif // PANEL_ASISTENTE_HPP
