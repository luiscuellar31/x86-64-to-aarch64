#include "opciones_ventana.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

void probarOpcionesValidas() {
    std::cout << "[Test] Probando las opciones de la ventana...\n";

    // Sin argumentos valen los valores por defecto.
    ResultadoDeOpcionesDeLaVentana resultado = analizarOpcionesDeLaVentana({});
    assert(resultado.exito && resultado.mensajeError.empty());
    assert(!resultado.opciones.mostrarAyuda);
    assert(resultado.opciones.puertoDelAsistente == 9931);
    assert(resultado.opciones.carpetaDeLaDocumentacion.empty());

    resultado = analizarOpcionesDeLaVentana({"--port", "8123", "--docs", "/ruta con espacios/proyecto"});
    assert(resultado.exito);
    assert(resultado.opciones.puertoDelAsistente == 8123);
    assert(resultado.opciones.carpetaDeLaDocumentacion == "/ruta con espacios/proyecto");

    // Los extremos del intervalo de puertos son validos.
    assert(analizarOpcionesDeLaVentana({"--port", "1"}).opciones.puertoDelAsistente == 1);
    assert(analizarOpcionesDeLaVentana({"--port", "65535"}).opciones.puertoDelAsistente == 65535);

    assert(analizarOpcionesDeLaVentana({"-h"}).opciones.mostrarAyuda);
    assert(analizarOpcionesDeLaVentana({"--help"}).opciones.mostrarAyuda);
}

void probarOpcionesInvalidas() {
    std::cout << "[Test] Probando el rechazo de opciones no validas...\n";

    for (const std::string& puerto : {"0", "65536", "99999", "123456", "-1", "80a", "", " 80", "8.0"}) {
        ResultadoDeOpcionesDeLaVentana resultado = analizarOpcionesDeLaVentana({"--port", puerto});
        assert(!resultado.exito);
        assert(resultado.mensajeError.find("no es un número entre 1 y 65535") != std::string::npos);
    }

    ResultadoDeOpcionesDeLaVentana sinValor = analizarOpcionesDeLaVentana({"--docs"});
    assert(!sinValor.exito);
    assert(sinValor.mensajeError == "Error: la opción '--docs' requiere un valor.");
    assert(!analizarOpcionesDeLaVentana({"--port"}).exito);

    // Un argumento que no es una opcion conocida se rechaza: la ventana no recibe archivos.
    for (const std::string& argumento : {"--puerto", "-x", "programa.s"}) {
        ResultadoDeOpcionesDeLaVentana resultado = analizarOpcionesDeLaVentana({argumento});
        assert(!resultado.exito);
        assert(resultado.mensajeError.find("opción desconocida '" + argumento + "'") != std::string::npos);
        assert(resultado.mensajeError.find("--help") != std::string::npos);
    }
}

void probarAyuda() {
    std::cout << "[Test] Probando el texto de ayuda...\n";

    std::ostringstream salida;
    mostrarAyudaDeLaVentana(salida);
    std::string ayuda = salida.str();
    assert(ayuda.find("Uso: x86_64_to_aarch64_gui [opciones]") == 0);
    for (const std::string& esperado : {"-h, --help", "--port <número>", "--docs <carpeta>", "9931", "Opciones:"}) {
        assert(ayuda.find(esperado) != std::string::npos);
    }
    // La ayuda esta en español, como la de la herramienta de linea de comandos.
    assert(ayuda.find("Usage") == std::string::npos && ayuda.find("Options") == std::string::npos);
}

void probarCarpetaDeLaDocumentacion() {
    std::cout << "[Test] Probando donde se busca la documentacion del asistente...\n";

    std::filesystem::path temporal = std::filesystem::temp_directory_path() / "prueba_opciones_ventana";
    std::filesystem::remove_all(temporal);
    std::filesystem::path carpetaDelEjecutable = temporal / "ejecutable";
    std::filesystem::path carpetaDeLasFuentes = temporal / "fuentes";
    std::filesystem::create_directories(carpetaDelEjecutable);

    // Sin documentacion junto al ejecutable, se usa la carpeta de fuentes.
    assert(elegirCarpetaDeLaDocumentacion("", carpetaDelEjecutable, carpetaDeLasFuentes) == carpetaDeLasFuentes);

    // Con el indice junto al ejecutable, se usa su carpeta.
    std::filesystem::create_directories(carpetaDelEjecutable / "docs" / "conocimiento");
    std::ofstream(carpetaDelEjecutable / "docs" / "conocimiento" / "INDICE.md") << "# Indice\n";
    assert(elegirCarpetaDeLaDocumentacion("", carpetaDelEjecutable, carpetaDeLasFuentes) == carpetaDelEjecutable);

    // La carpeta indicada al iniciar la ventana tiene prioridad sobre las dos, exista o no:
    // si no sirve, el asistente lo dira al cargarla.
    assert(elegirCarpetaDeLaDocumentacion("/otra/carpeta", carpetaDelEjecutable, carpetaDeLasFuentes) ==
           std::filesystem::path("/otra/carpeta"));

    std::filesystem::remove_all(temporal);
}

int main() {
    std::cout << "=== Pruebas de las opciones de la ventana ===\n";
    probarOpcionesValidas();
    probarOpcionesInvalidas();
    probarAyuda();
    probarCarpetaDeLaDocumentacion();
    std::cout << "Todas las pruebas de las opciones de la ventana pasaron con exito.\n";
    return 0;
}
