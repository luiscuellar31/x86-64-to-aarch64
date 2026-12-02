#include "base_conocimiento.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>

static bool empiezaCon(const std::string& texto, const std::string& prefijo) {
    return texto.compare(0, prefijo.size(), prefijo) == 0;
}

static bool tieneContenido(const std::string& texto) {
    return texto.find_first_not_of(" \t\r\n") != std::string::npos;
}

// Nivel de un encabezado Markdown: 1 para "# ", 2 para "## ", hasta 6. Devuelve 0 si la linea no lo es.
static size_t nivelDeEncabezado(const std::string& linea) {
    size_t almohadillas = 0;
    while (almohadillas < linea.size() && linea[almohadillas] == '#') {
        almohadillas++;
    }
    bool tieneEspacioDespues = almohadillas < linea.size() && linea[almohadillas] == ' ';
    if (almohadillas < 1 || almohadillas > 6 || !tieneEspacioDespues) {
        return 0;
    }
    return almohadillas;
}

static std::string unirTitulos(const std::vector<std::string>& titulos) {
    std::string ruta;
    for (const std::string& titulo : titulos) {
        if (!ruta.empty()) {
            ruta += " > ";
        }
        ruta += titulo;
    }
    return ruta;
}

std::vector<Fragmento> dividirEnFragmentos(const std::string& documento, const std::string& markdown) {
    std::vector<Fragmento> fragmentos;
    // Encabezados abiertos desde el titulo del documento hasta la seccion actual, uno por nivel.
    std::vector<std::string> titulosAbiertos;
    Fragmento fragmentoActual;
    fragmentoActual.documento = documento;
    bool dentroDeBloqueDeCodigo = false;

    std::stringstream lineas(markdown);
    std::string linea;
    while (std::getline(lineas, linea)) {
        if (empiezaCon(linea, "```")) {
            dentroDeBloqueDeCodigo = !dentroDeBloqueDeCodigo;
        }

        size_t nivel = 0;
        if (!dentroDeBloqueDeCodigo) {
            nivel = nivelDeEncabezado(linea);
        }
        if (nivel == 0) {
            fragmentoActual.texto += linea + "\n";
            continue;
        }

        // Un encabezado cierra el fragmento anterior y abre el suyo.
        if (tieneContenido(fragmentoActual.texto) && !fragmentoActual.titulo.empty()) {
            fragmentos.push_back(fragmentoActual);
        }
        // Los encabezados de su mismo nivel o mas profundos dejan de contener a lo que sigue.
        if (titulosAbiertos.size() >= nivel) {
            titulosAbiertos.resize(nivel - 1);
        }
        std::string titulo = linea.substr(nivel + 1);
        titulosAbiertos.push_back(titulo);

        fragmentoActual.titulo = titulo;
        fragmentoActual.ruta = unirTitulos(titulosAbiertos);
        fragmentoActual.texto.clear();
    }

    if (tieneContenido(fragmentoActual.texto) && !fragmentoActual.titulo.empty()) {
        fragmentos.push_back(fragmentoActual);
    }
    return fragmentos;
}

std::vector<std::string> documentosEnlazadosEnElIndice(const std::string& markdownDelIndice) {
    std::vector<std::string> documentos;
    std::stringstream lineas(markdownDelIndice);
    std::string linea;
    while (std::getline(lineas, linea)) {
        // Solo cuentan las filas de las tablas; un enlace en la prosa no añade un documento a la base.
        if (!empiezaCon(linea, "|")) {
            continue;
        }
        // Un enlace Markdown tiene la forma [texto](ruta).
        size_t inicioDeRuta = linea.find("](");
        if (inicioDeRuta == std::string::npos) {
            continue;
        }
        inicioDeRuta += 2;
        size_t finDeRuta = linea.find(')', inicioDeRuta);
        if (finDeRuta == std::string::npos) {
            continue;
        }
        documentos.push_back(linea.substr(inicioDeRuta, finDeRuta - inicioDeRuta));
    }
    return documentos;
}

static std::string leerArchivo(const std::filesystem::path& ruta) {
    std::ifstream archivo(ruta);
    if (!archivo.is_open()) {
        throw std::runtime_error("no se pudo leer " + ruta.string());
    }
    std::stringstream contenido;
    contenido << archivo.rdbuf();
    return contenido.str();
}

std::vector<Fragmento> cargarBaseDeConocimiento(const std::filesystem::path& raizDelProyecto) {
    std::filesystem::path carpetaDelIndice = raizDelProyecto / "docs" / "conocimiento";
    std::string indice = leerArchivo(carpetaDelIndice / "INDICE.md");

    std::vector<Fragmento> fragmentos;
    for (const std::string& enlace : documentosEnlazadosEnElIndice(indice)) {
        // Los enlaces del indice son relativos a su carpeta; el nombre del documento, a la raiz.
        std::filesystem::path rutaDelDocumento = (carpetaDelIndice / enlace).lexically_normal();
        std::string nombreDelDocumento = rutaDelDocumento.lexically_relative(raizDelProyecto).generic_string();

        for (const Fragmento& fragmento : dividirEnFragmentos(nombreDelDocumento, leerArchivo(rutaDelDocumento))) {
            fragmentos.push_back(fragmento);
        }
    }
    return fragmentos;
}
