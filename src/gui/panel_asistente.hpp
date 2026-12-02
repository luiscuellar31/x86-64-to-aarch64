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

class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QPlainTextEdit;
class QPushButton;

// Puerto en el que llama-server escucha si no se le indica otro.
inline constexpr int kPuertoPorDefectoDelServicio = 9931;
// Espera maxima de una respuesta. Sin razonamiento, la mas lenta de las medidas tardo 20 segundos.
inline constexpr int kTiempoMaximoDeRespuestaMs = 60000;

/**
 * @brief Panel del asistente didactico: una pregunta, la respuesta de un modelo local y su material.
 *
 * Busca en la documentacion del proyecto los fragmentos pertinentes para la pregunta, les suma
 * los datos de la linea seleccionada y envia todo al servicio del modelo, que es un proceso
 * aparte en este mismo equipo. El panel solo se dirige a 127.0.0.1: ninguna consulta sale del
 * equipo. No interviene en la traduccion, y si el servicio no responde lo indica sin afectar
 * al resto de la ventana. Cada pregunta es independiente: no hay historial de conversacion.
 */
class PanelAsistente : public QWidget {
public:
    /**
     * @param raizDelProyecto Carpeta que contiene docs/conocimiento/INDICE.md.
     * @param puertoDelServicio Puerto de 127.0.0.1 donde escucha el servicio del modelo.
     * @param tiempoMaximoDeRespuestaMs Espera tras la cual una consulta se cancela.
     */
    PanelAsistente(const std::filesystem::path& raizDelProyecto, int puertoDelServicio,
                   int tiempoMaximoDeRespuestaMs, QWidget* padre = nullptr);

    // Linea del programa a la que se referiran las preguntas siguientes. Si la linea no tiene
    // traduccion ni diagnosticos, las preguntas se responden solo con la documentacion.
    void fijarLineaSeleccionada(const ResultadoTraduccion& resultado, int lineaX86);

private:
    QLineEdit* pregunta;
    QPushButton* botonPreguntar;
    QLabel* contexto;
    QLabel* estado;
    QPlainTextEdit* respuesta;
    QNetworkAccessManager* red;

    QString direccionDelServicio; // 127.0.0.1:<puerto>
    int tiempoMaximoDeRespuestaMs;

    // Vacio si la documentacion no pudo leerse: entonces el panel no admite preguntas.
    std::optional<Recuperador> recuperador;

    std::string descripcionDeLaLinea;
    int lineaSeleccionada = 0; // 0 si la linea actual no tiene nada que describir

    // Consulta en curso y linea a la que se refiere, tal como eran al preguntar: el cursor
    // puede moverse mientras el modelo responde.
    ConsultaPreparada consultaEnCurso;
    int lineaDeLaConsultaEnCurso = 0;

    void crearControles();
    void cargarDocumentacion(const std::filesystem::path& raizDelProyecto);

    // Pasos de una consulta, en el orden en que ocurren.
    void preguntar();
    void comprobarServicio();
    void atenderEstadoDelServicio(QNetworkReply* respuestaHttp);
    void enviarConsulta();
    void atenderRespuestaDelModelo(QNetworkReply* respuestaHttp);

    // Deja el panel listo para otra pregunta y muestra como termino esta.
    void terminarConsulta(const QString& textoDeEstado);
};

#endif // PANEL_ASISTENTE_HPP
