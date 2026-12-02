#include "estilo_visual.hpp"
#include "opciones_ventana.hpp"
#include "ventana_traductor.hpp"
#include <QApplication>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char* argv[]) {
    QApplication aplicacion(argc, argv);

    // QApplication ya retiro las opciones propias de Qt. El primer argumento es el nombre del programa.
    std::vector<std::string> argumentos;
    QStringList argumentosRecibidos = aplicacion.arguments();
    for (qsizetype indice = 1; indice < argumentosRecibidos.size(); ++indice) {
        argumentos.push_back(argumentosRecibidos[indice].toStdString());
    }

    ResultadoDeOpcionesDeLaVentana analisis = analizarOpcionesDeLaVentana(argumentos);
    if (!analisis.exito) {
        std::cerr << analisis.mensajeError << "\n";
        return 1;
    }
    if (analisis.opciones.mostrarAyuda) {
        mostrarAyudaDeLaVentana(std::cout);
        return 0;
    }

    std::filesystem::path carpetaDelEjecutable = QCoreApplication::applicationDirPath().toStdString();
    std::filesystem::path raizDelProyecto = elegirCarpetaDeLaDocumentacion(
        analisis.opciones.carpetaDeLaDocumentacion, carpetaDelEjecutable, RAIZ_PROYECTO);

    aplicarEstiloVisual(aplicacion);
    VentanaTraductor ventana(raizDelProyecto, analisis.opciones.puertoDelAsistente);
    ventana.show();
    return aplicacion.exec();
}
