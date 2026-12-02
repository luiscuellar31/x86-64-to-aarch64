#include <cassert>
#include <filesystem>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "base_conocimiento.hpp"

static const std::filesystem::path kRaizDelProyecto = RAIZ_PROYECTO;

void probarDivisionEnFragmentos() {
    std::cout << "[Test] Probando la division de un documento en fragmentos...\n";

    std::string markdown =
        "# Documento\n"
        "\n"
        "Presentacion.\n"
        "\n"
        "## 1. Primera\n"
        "\n"
        "### 1.1. Detalle\n"
        "Texto del detalle.\n"
        "```bash\n"
        "# Esto es un comentario de consola, no un encabezado\n"
        "cmake --build build\n"
        "```\n"
        "## 2. Segunda\n"
        "Texto de la segunda.\n"
        "#SinEspacio no es encabezado\n";

    std::vector<Fragmento> fragmentos = dividirEnFragmentos("docs/PRUEBA.md", markdown);
    // "1. Primera" solo agrupa una subseccion: no tiene contenido propio y no produce fragmento.
    assert(fragmentos.size() == 3);

    assert(fragmentos[0].documento == "docs/PRUEBA.md");
    assert(fragmentos[0].titulo == "Documento");
    assert(fragmentos[0].ruta == "Documento");
    assert(fragmentos[0].texto.find("Presentacion.") != std::string::npos);

    assert(fragmentos[1].titulo == "1.1. Detalle");
    assert(fragmentos[1].ruta == "Documento > 1. Primera > 1.1. Detalle");
    // La almohadilla dentro del bloque de codigo pertenece al texto del fragmento.
    assert(fragmentos[1].texto.find("# Esto es un comentario de consola") != std::string::npos);
    assert(fragmentos[1].texto.find("Segunda") == std::string::npos);

    assert(fragmentos[2].titulo == "2. Segunda");
    // Al volver a un nivel superior, la ruta deja atras las subsecciones anteriores.
    assert(fragmentos[2].ruta == "Documento > 2. Segunda");
    assert(fragmentos[2].texto.find("#SinEspacio no es encabezado") != std::string::npos);

    assert(dividirEnFragmentos("vacio.md", "").empty());
    assert(dividirEnFragmentos("sin_titulo.md", "Solo texto, sin encabezados.\n").empty());
}

void probarEnlacesDelIndice() {
    std::cout << "[Test] Probando la lectura de los documentos del indice...\n";

    std::string indice =
        "# Base\n"
        "Los requisitos estan en [OTRO.md](../OTRO.md), que no es parte de la base por estar en la prosa.\n"
        "| Documento | Que responde |\n"
        "| :--- | :--- |\n"
        "| [UNO.md](../UNO.md) | Algo. |\n"
        "| [DOS.md](DOS.md) | Otra cosa. |\n"
        "| Sin enlace | Nada. |\n";
    std::vector<std::string> documentos = documentosEnlazadosEnElIndice(indice);
    assert(documentos.size() == 2);
    assert(documentos[0] == "../UNO.md");
    assert(documentos[1] == "DOS.md");
}

void probarCargaDeLaBase() {
    std::cout << "[Test] Probando la carga de la base de conocimiento del proyecto...\n";

    std::vector<Fragmento> fragmentos = cargarBaseDeConocimiento(kRaizDelProyecto);
    assert(!fragmentos.empty());

    std::map<std::string, int> fragmentosPorDocumento;
    bool tieneLaReglaDeFlags = false;
    for (const Fragmento& fragmento : fragmentos) {
        fragmentosPorDocumento[fragmento.documento]++;
        assert(!fragmento.titulo.empty());
        assert(fragmento.texto.find_first_not_of(" \t\r\n") != std::string::npos);
        if (fragmento.documento == "docs/POLITICA_FLAGS.md" && fragmento.titulo == "4.2. Regla") {
            tieneLaReglaDeFlags = true;
            assert(fragmento.ruta == "Política de Tratamiento de Flags > 4. Control de dependencias de flags > 4.2. Regla");
        }
    }
    assert(tieneLaReglaDeFlags);

    // Los once documentos del indice, con sus rutas relativas a la raiz del proyecto.
    assert(fragmentosPorDocumento.size() == 11);
    for (const auto& documento : {"docs/SINTAXIS_ENTRADA.md", "docs/INSTRUCCIONES_SOPORTADAS.md",
                                  "docs/POLITICA_REGISTROS.md", "docs/POLITICA_FLAGS.md", "docs/ALCANCE_ABI.md",
                                  "docs/METRICAS.md", "ARCHITECTURE.md", "docs/ASISTENTE_DIDACTICO.md",
                                  "docs/conocimiento/REGLAS_TRADUCCION.md", "docs/conocimiento/DIAGNOSTICOS.md",
                                  "docs/conocimiento/EJEMPLOS.md"}) {
        assert(fragmentosPorDocumento.count(documento) == 1);
    }
    // Ni el README ni el propio indice forman parte de la base.
    assert(fragmentosPorDocumento.count("README.md") == 0);
    assert(fragmentosPorDocumento.count("docs/conocimiento/INDICE.md") == 0);

    // Cada regla de traduccion queda en su propio fragmento.
    assert(fragmentosPorDocumento["docs/conocimiento/REGLAS_TRADUCCION.md"] >= 28);
}

int main() {
    std::cout << "=== Pruebas del asistente didactico: base de conocimiento ===\n";
    probarDivisionEnFragmentos();
    probarEnlacesDelIndice();
    probarCargaDeLaBase();
    std::cout << "Todas las pruebas del asistente pasaron con exito.\n";
    return 0;
}
