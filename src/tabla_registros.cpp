#include "tabla_registros.hpp"
#include <cctype>
#include <unordered_map>
#include <unordered_set>

static std::string aMinusculasInterno(const std::string& texto) {
    std::string resultado = "";
    for (char caracter : texto) {
        resultado += static_cast<char>(std::tolower(static_cast<unsigned char>(caracter)));
    }
    return resultado;
}

// Mapa con la correspondencia inyectiva definida en POLITICA_REGISTROS.md
static const std::unordered_map<std::string, std::string> kMapeoRegistros = {
    {"rax", "x0"},
    {"rdi", "x1"},
    {"rsi", "x2"},
    {"rdx", "x3"},
    {"rcx", "x4"},
    {"r8",  "x5"},
    {"r9",  "x6"},
    {"r10", "x7"},
    {"r11", "x8"},
    {"rbx", "x19"},
    {"r12", "x20"},
    {"r13", "x21"},
    {"r14", "x22"},
    {"r15", "x23"},
    {"rbp", "x29"},
    {"rsp", "sp"}
};

// Subregistros x86 de 32, 16 y 8 bits excluidos del subconjunto de 64 bits
static const std::unordered_set<std::string> kSubregistros = {
    // 32-bit
    "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp",
    "r8d", "r9d", "r10d", "r11d", "r12d", "r13d", "r14d", "r15d",
    // 16-bit
    "ax", "bx", "cx", "dx", "si", "di", "bp", "sp",
    "r8w", "r9w", "r10w", "r11w", "r12w", "r13w", "r14w", "r15w",
    // 8-bit
    "al", "bl", "cl", "dl", "ah", "bh", "ch", "dh",
    "sil", "dil", "bpl", "spl",
    "r8b", "r9b", "r10b", "r11b", "r12b", "r13b", "r14b", "r15b"
};

// Conjunto comprobado con el ensamblador de Clang para aarch64: los nombres que rechaza como etiqueta.
static std::unordered_set<std::string> construirNombresReservadosAArch64() {
    std::unordered_set<std::string> nombres = {
        "sp", "wsp", "xzr", "wzr", "lr", "fp", "nzcv", "fpcr", "fpsr", "ffr", "vg", "zt0"
    };

    // Familias numeradas del 0 al 31: generales (x, w) y vectoriales (b, h, s, d, q, v).
    const std::string familiasNumeradas = "xwbhsdqv";
    for (char familia : familiasNumeradas) {
        for (int numero = 0; numero <= 31; numero++) {
            std::string nombre(1, familia);
            nombre += std::to_string(numero);
            nombres.insert(nombre);
        }
    }
    return nombres;
}

static const std::unordered_set<std::string> kNombresReservadosAArch64 = construirNombresReservadosAArch64();

bool esNombreReservadoAArch64(const std::string& nombre) {
    std::string nombreNormalizado = aMinusculasInterno(nombre);
    return kNombresReservadosAArch64.find(nombreNormalizado) != kNombresReservadosAArch64.end();
}

bool esRegistroX86(const std::string& nombre) {
    std::string nombreNormalizado = aMinusculasInterno(nombre);
    return kMapeoRegistros.find(nombreNormalizado) != kMapeoRegistros.end();
}

bool esSubregistroX86(const std::string& nombre) {
    std::string nombreNormalizado = aMinusculasInterno(nombre);
    return kSubregistros.find(nombreNormalizado) != kSubregistros.end();
}

bool esRegistroX86Cualquiera(const std::string& nombre) {
    return esRegistroX86(nombre) || esSubregistroX86(nombre);
}

std::string normalizarNombreRegistro(const std::string& nombre) {
    return aMinusculasInterno(nombre);
}

std::string obtenerEquivalenteAArch64(const std::string& registroX86) {
    std::string nombreNormalizado = aMinusculasInterno(registroX86);
    auto iterador = kMapeoRegistros.find(nombreNormalizado);
    if (iterador != kMapeoRegistros.end()) {
        return iterador->second;
    }
    return "";
}
