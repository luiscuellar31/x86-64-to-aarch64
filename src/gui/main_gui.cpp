#include "panel_asistente.hpp"
#include "ventana_traductor.hpp"
#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <filesystem>
#include <iostream>

int main(int argc, char* argv[]) {
    QApplication aplicacion(argc, argv);

    QCommandLineParser opciones;
    opciones.setApplicationDescription("Traductor didáctico de x86-64 a AArch64, con un asistente local.");
    opciones.addHelpOption();
    QCommandLineOption opcionDocumentacion("documentacion",
        "Carpeta del proyecto cuya documentación consulta el asistente (contiene docs/conocimiento/INDICE.md).",
        "carpeta", RAIZ_PROYECTO);
    QCommandLineOption opcionPuerto("puerto",
        "Puerto de 127.0.0.1 donde escucha el servicio del modelo.",
        "numero", QString::number(kPuertoPorDefectoDelServicio));
    opciones.addOption(opcionDocumentacion);
    opciones.addOption(opcionPuerto);
    opciones.process(aplicacion);

    bool puertoEsNumero = false;
    int puertoDelAsistente = opciones.value(opcionPuerto).toInt(&puertoEsNumero);
    if (!puertoEsNumero || puertoDelAsistente < 1 || puertoDelAsistente > 65535) {
        std::cerr << "Error: el puerto debe ser un número entre 1 y 65535\n";
        return 2;
    }
    std::filesystem::path raizDelProyecto = opciones.value(opcionDocumentacion).toStdString();

    VentanaTraductor ventana(raizDelProyecto, puertoDelAsistente);
    ventana.show();
    return aplicacion.exec();
}
