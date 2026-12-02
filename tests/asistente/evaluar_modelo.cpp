#include "base_conocimiento.hpp"
#include "calificacion_respuesta.hpp"
#include "compositor_consulta.hpp"
#include "contexto_de_linea.hpp"
#include "preguntas_evaluacion.hpp"
#include "recuperador.hpp"
#include "traductor.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <vector>

// Pasa las preguntas de evaluacion por un modelo servido con llama-server y escribe un informe
// en Markdown: un resumen, una fila por pregunta y el texto de cada respuesta para revisarlo.
// El modelo recibe exactamente lo que recibiria desde la ventana: los fragmentos recuperados,
// la linea seleccionada si la pregunta la tiene, y la pregunta.

static const size_t kFragmentosParaElModelo = 5;
// Limite de la respuesta, incluido el razonamiento previo de los modelos que razonan.
static const int kMaximoDeTokens = 2048;
static const int kTiempoMaximoMs = 300000;

// Lo que se mide de una pregunta.
struct RespuestaMedida {
    std::string texto;
    bool consultoAlModelo = false;
    bool huboError = false;
    double segundos = 0;
    int tokensDeEntrada = 0;
    int tokensDeSalida = 0; // Incluye los del razonamiento
    int caracteresDeRazonamiento = 0;
    size_t fragmentosEnviados = 0;
};

// Envia la consulta al servicio y espera la respuesta completa.
static RespuestaMedida consultarAlModelo(QNetworkAccessManager& red, const QString& urlDelServicio,
                                         const ConsultaAlModelo& consulta, const std::string& razonamiento) {
    QJsonObject mensajeDeSistema;
    mensajeDeSistema["role"] = "system";
    mensajeDeSistema["content"] = QString::fromStdString(consulta.instrucciones);
    QJsonObject mensajeDeUsuario;
    mensajeDeUsuario["role"] = "user";
    mensajeDeUsuario["content"] = QString::fromStdString(consulta.mensaje);
    QJsonArray mensajes;
    mensajes.append(mensajeDeSistema);
    mensajes.append(mensajeDeUsuario);

    QJsonObject cuerpo;
    cuerpo["messages"] = mensajes;
    // Temperatura cero y semilla fija: la misma consulta debe dar la misma respuesta.
    cuerpo["temperature"] = 0;
    cuerpo["seed"] = 1;
    cuerpo["max_tokens"] = kMaximoDeTokens;
    if (razonamiento != "modelo") {
        QJsonObject opcionesDeLaPlantilla;
        opcionesDeLaPlantilla["enable_thinking"] = (razonamiento == "si");
        cuerpo["chat_template_kwargs"] = opcionesDeLaPlantilla;
    }

    QNetworkRequest solicitud(QUrl(urlDelServicio + "/v1/chat/completions"));
    solicitud.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    solicitud.setTransferTimeout(kTiempoMaximoMs);

    QElapsedTimer cronometro;
    cronometro.start();
    QNetworkReply* respuestaHttp = red.post(solicitud, QJsonDocument(cuerpo).toJson(QJsonDocument::Compact));
    QEventLoop espera;
    QObject::connect(respuestaHttp, &QNetworkReply::finished, &espera, &QEventLoop::quit);
    espera.exec();

    RespuestaMedida medida;
    medida.consultoAlModelo = true;
    medida.segundos = static_cast<double>(cronometro.elapsed()) / 1000.0;

    QByteArray contenidoHttp = respuestaHttp->readAll();
    if (respuestaHttp->error() != QNetworkReply::NoError) {
        medida.huboError = true;
        medida.texto = "ERROR: " + respuestaHttp->errorString().toStdString();
        respuestaHttp->deleteLater();
        return medida;
    }
    respuestaHttp->deleteLater();

    QJsonObject respuestaJson = QJsonDocument::fromJson(contenidoHttp).object();
    QJsonArray opciones = respuestaJson["choices"].toArray();
    if (opciones.isEmpty()) {
        medida.huboError = true;
        medida.texto = "ERROR: la respuesta del servicio no contiene ninguna opcion";
        return medida;
    }
    QJsonObject mensaje = opciones[0].toObject()["message"].toObject();
    medida.texto = mensaje["content"].toString().trimmed().toStdString();
    medida.caracteresDeRazonamiento = static_cast<int>(mensaje["reasoning_content"].toString().size());

    QJsonObject tiempos = respuestaJson["timings"].toObject();
    medida.tokensDeEntrada = tiempos["prompt_n"].toInt() + tiempos["cache_n"].toInt();
    medida.tokensDeSalida = tiempos["predicted_n"].toInt();
    return medida;
}

// Responde una pregunta de evaluacion como lo haria el asistente.
static RespuestaMedida responderPregunta(const PreguntaDeEvaluacion& pregunta, const Recuperador& recuperador,
                                         QNetworkAccessManager& red, const QString& urlDelServicio,
                                         const std::string& razonamiento) {
    std::string lineaSeleccionada;
    if (!pregunta.programa.empty()) {
        ResultadoTraduccion resultado = Traductor::traducir(pregunta.programa);
        lineaSeleccionada = describirLineaTraducida(resultado, pregunta.linea);
    }

    // La busqueda usa tambien la linea seleccionada: nombra la regla, las instrucciones y el diagnostico.
    std::string textoDeBusqueda = pregunta.pregunta + "\n" + lineaSeleccionada;
    ResultadoDeBusqueda busqueda = recuperador.buscar(textoDeBusqueda, kFragmentosParaElModelo);

    // Sin fragmentos ni linea no hay material con el que responder: se declina sin consultar al modelo.
    if (busqueda.fragmentos.empty() && lineaSeleccionada.empty()) {
        RespuestaMedida medida;
        medida.texto = kRespuestaSinCobertura;
        return medida;
    }

    ConsultaAlModelo consulta = componerConsulta(pregunta.pregunta, lineaSeleccionada, busqueda.fragmentos);
    RespuestaMedida medida = consultarAlModelo(red, urlDelServicio, consulta, razonamiento);
    medida.fragmentosEnviados = busqueda.fragmentos.size();
    return medida;
}

static std::string unir(const std::vector<std::string>& textos) {
    std::string unido;
    for (const std::string& texto : textos) {
        if (!unido.empty()) {
            unido += ", ";
        }
        unido += texto;
    }
    if (unido.empty()) {
        return "-";
    }
    return unido;
}

static std::string siONo(bool valor) {
    if (valor) {
        return "sí";
    }
    return "no";
}

static double mediana(std::vector<double> valores) {
    if (valores.empty()) {
        return 0;
    }
    std::sort(valores.begin(), valores.end());
    return valores[valores.size() / 2];
}

// Totales del informe.
struct ResumenDeEvaluacion {
    std::map<std::string, int> preguntasPorCategoria;
    std::map<std::string, int> correctasPorCategoria;
    int correctas = 0;
    int erroresDelServicio = 0;
    int respondidas = 0;
    int respondidasConFuentes = 0;
    int agotaronElLimiteRazonando = 0;
    std::vector<double> segundosPorConsulta;
    double segundosTotales = 0;
    double segundosMaximos = 0;
    double tokensDeSalida = 0;
    int mayorEntradaEnTokens = 0;
};

static ResumenDeEvaluacion resumir(const std::vector<PreguntaDeEvaluacion>& preguntas,
                                   const std::vector<RespuestaMedida>& respuestas) {
    ResumenDeEvaluacion resumen;
    for (size_t indice = 0; indice < preguntas.size(); ++indice) {
        const PreguntaDeEvaluacion& pregunta = preguntas[indice];
        const RespuestaMedida& medida = respuestas[indice];

        resumen.preguntasPorCategoria[pregunta.categoria]++;
        if (medida.huboError) {
            resumen.erroresDelServicio++;
            continue;
        }
        if (respuestaEsCorrecta(pregunta, medida.texto)) {
            resumen.correctas++;
            resumen.correctasPorCategoria[pregunta.categoria]++;
        }
        if (!medida.consultoAlModelo) {
            continue;
        }

        resumen.segundosPorConsulta.push_back(medida.segundos);
        resumen.segundosTotales += medida.segundos;
        if (medida.segundos > resumen.segundosMaximos) {
            resumen.segundosMaximos = medida.segundos;
        }
        resumen.tokensDeSalida += medida.tokensDeSalida;
        if (medida.tokensDeEntrada > resumen.mayorEntradaEnTokens) {
            resumen.mayorEntradaEnTokens = medida.tokensDeEntrada;
        }

        if (medida.texto.empty()) {
            // El modelo gasto todo el limite de salida razonando y no llego a escribir la respuesta.
            resumen.agotaronElLimiteRazonando++;
        } else if (comportamientoObservado(medida.texto) == "responder") {
            resumen.respondidas++;
            if (medida.texto.find("Fuentes:") != std::string::npos) {
                resumen.respondidasConFuentes++;
            }
        }
    }
    return resumen;
}

static void escribirResumen(const ResumenDeEvaluacion& resumen, size_t totalDePreguntas,
                            const std::string& razonamiento) {
    double tokensPorSegundo = 0;
    if (resumen.segundosTotales > 0) {
        tokensPorSegundo = resumen.tokensDeSalida / resumen.segundosTotales;
    }

    std::cout << "# Evaluación de un modelo\n\n"
              << "Razonamiento: " << razonamiento << ". Fragmentos por consulta: " << kFragmentosParaElModelo
              << ". Límite de salida: " << kMaximoDeTokens << " tokens.\n\n"
              << "## Resumen\n\n"
              << "- Respuestas correctas: " << resumen.correctas << " de " << totalDePreguntas << ".\n";
    for (const auto& entrada : resumen.preguntasPorCategoria) {
        int correctasDeLaCategoria = 0;
        auto correctas = resumen.correctasPorCategoria.find(entrada.first);
        if (correctas != resumen.correctasPorCategoria.end()) {
            correctasDeLaCategoria = correctas->second;
        }
        std::cout << "- Categoría " << entrada.first << ": " << correctasDeLaCategoria << " de " << entrada.second
                  << ".\n";
    }
    std::cout << "- Consultas al modelo: " << resumen.segundosPorConsulta.size() << "; errores del servicio: "
              << resumen.erroresDelServicio << "; agotaron el límite razonando, sin llegar a responder: "
              << resumen.agotaronElLimiteRazonando << ".\n"
              << "- Respuestas con línea de fuentes: " << resumen.respondidasConFuentes << " de "
              << resumen.respondidas << ".\n"
              << "- Segundos por consulta: " << mediana(resumen.segundosPorConsulta) << " de mediana, "
              << resumen.segundosMaximos << " como máximo, " << resumen.segundosTotales << " en total.\n"
              << "- Tokens de salida por segundo, contando el tiempo de lectura de la consulta: "
              << tokensPorSegundo << ".\n"
              << "- Mayor consulta: " << resumen.mayorEntradaEnTokens << " tokens de entrada.\n\n";
}

static void escribirFilasYRespuestas(const std::vector<PreguntaDeEvaluacion>& preguntas,
                                     const std::vector<RespuestaMedida>& respuestas) {
    std::cout << "## Una fila por pregunta\n\n"
              << "| Pregunta | Esperado | Observado | Correcta | Datos que faltan | Segundos | Tokens de salida "
              << "| Razonamiento (caracteres) |\n"
              << "| :--- | :--- | :--- | :--- | :--- | ---: | ---: | ---: |\n";
    for (size_t indice = 0; indice < preguntas.size(); ++indice) {
        const PreguntaDeEvaluacion& pregunta = preguntas[indice];
        const RespuestaMedida& medida = respuestas[indice];
        std::string observado = comportamientoObservado(medida.texto);
        if (!medida.consultoAlModelo) {
            observado += " (sin consultar al modelo)";
        }
        bool correcta = !medida.huboError && respuestaEsCorrecta(pregunta, medida.texto);
        std::cout << "| " << pregunta.id << " | " << pregunta.esperado << " | " << observado << " | "
                  << siONo(correcta) << " | " << unir(datosQueFaltan(pregunta, medida.texto)) << " | "
                  << medida.segundos << " | " << medida.tokensDeSalida << " | " << medida.caracteresDeRazonamiento
                  << " |\n";
    }

    std::cout << "\n## Respuestas\n";
    for (size_t indice = 0; indice < preguntas.size(); ++indice) {
        std::cout << "\n### " << preguntas[indice].id << " " << preguntas[indice].pregunta << "\n\n"
                  << respuestas[indice].texto << "\n";
    }
}

int main(int argc, char* argv[]) {
    QCoreApplication aplicacion(argc, argv);
    if (argc != 4) {
        std::cerr << "Uso: evaluar_modelo <raiz_del_proyecto> <url_del_servicio> <razonamiento>\n"
                  << "  url_del_servicio: por ejemplo http://127.0.0.1:9931\n"
                  << "  razonamiento: si, no, o modelo para dejar el comportamiento propio del modelo\n";
        return 2;
    }
    std::filesystem::path raiz = argv[1];
    QString urlDelServicio = QString::fromLocal8Bit(argv[2]);
    std::string razonamiento = argv[3];
    if (razonamiento != "si" && razonamiento != "no" && razonamiento != "modelo") {
        std::cerr << "Error: el razonamiento debe ser si, no o modelo\n";
        return 2;
    }

    try {
        Recuperador recuperador(cargarBaseDeConocimiento(raiz));
        std::vector<PreguntaDeEvaluacion> preguntas =
            leerPreguntasDeEvaluacion(raiz / "tests" / "asistente" / "preguntas_evaluacion.txt");
        QNetworkAccessManager red;

        std::vector<RespuestaMedida> respuestas;
        for (const PreguntaDeEvaluacion& pregunta : preguntas) {
            RespuestaMedida medida = responderPregunta(pregunta, recuperador, red, urlDelServicio, razonamiento);
            // El avance va a la salida de error para no mezclarse con el informe.
            std::cerr << pregunta.id << ": " << medida.segundos << " s\n";
            respuestas.push_back(medida);
        }

        escribirResumen(resumir(preguntas, respuestas), preguntas.size(), razonamiento);
        escribirFilasYRespuestas(preguntas, respuestas);
    } catch (const std::exception& error) {
        std::cerr << "Error al evaluar el modelo: " << error.what() << "\n";
        return 1;
    }
    return 0;
}
