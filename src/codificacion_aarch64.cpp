#include "codificacion_aarch64.hpp"

// Cuenta cuantos de los cuatro bloques de 16 bits del valor son distintos de cero.
static int contarBloquesNoNulos(uint64_t valor) {
    int bloquesNoNulos = 0;
    for (int bloque = 0; bloque < 4; ++bloque) {
        uint64_t bitsDelBloque = (valor >> (16 * bloque)) & 0xFFFF;
        if (bitsDelBloque != 0) {
            bloquesNoNulos++;
        }
    }
    return bloquesNoNulos;
}

static int contarBitsEnUno(uint64_t valor) {
    int bitsEnUno = 0;
    while (valor != 0) {
        bitsEnUno += static_cast<int>(valor & 1);
        valor >>= 1;
    }
    return bitsEnUno;
}

// Indica si los unos del elemento, visto como un anillo de tamanoEnBits bits, forman un solo bloque.
static bool esUnSoloBloqueDeUnos(uint64_t elemento, int tamanoEnBits, uint64_t mascara) {
    // Al rotar el anillo una posicion, un bloque unico cambia exactamente dos bits: sus dos bordes.
    uint64_t rotado = ((elemento << 1) | (elemento >> (tamanoEnBits - 1))) & mascara;
    return contarBitsEnUno(elemento ^ rotado) == 2;
}

bool esInmediatoLogico(int64_t valor) {
    uint64_t bits = static_cast<uint64_t>(valor);

    // El elemento que se repite puede medir 2, 4, 8, 16, 32 o 64 bits.
    for (int tamanoEnBits = 2; tamanoEnBits <= 64; tamanoEnBits *= 2) {
        uint64_t mascara = ~0ULL;
        if (tamanoEnBits < 64) {
            mascara = (1ULL << tamanoEnBits) - 1;
        }
        uint64_t elemento = bits & mascara;

        bool seRepite = true;
        for (int posicion = tamanoEnBits; posicion < 64; posicion += tamanoEnBits) {
            if (((bits >> posicion) & mascara) != elemento) {
                seRepite = false;
            }
        }

        if (seRepite && esUnSoloBloqueDeUnos(elemento, tamanoEnBits, mascara)) {
            return true;
        }
    }
    return false;
}

bool esInmediatoDeMovimiento(int64_t valor) {
    uint64_t bits = static_cast<uint64_t>(valor);
    bool cabeEnUnBloque = contarBloquesNoNulos(bits) <= 1;
    bool suComplementoCabeEnUnBloque = contarBloquesNoNulos(~bits) <= 1;
    return cabeEnUnBloque || suComplementoCabeEnUnBloque || esInmediatoLogico(valor);
}

bool esInmediatoAritmetico(int64_t valor) {
    // La magnitud se calcula sin signo para que el minimo de int64_t no desborde al negarlo.
    uint64_t magnitud = static_cast<uint64_t>(valor);
    if (valor < 0) {
        magnitud = 0 - magnitud;
    }

    bool cabeEnDoceBits = magnitud <= 4095;
    bool cabeDesplazadoDoceBits = magnitud % 4096 == 0 && magnitud / 4096 <= 4095;
    return cabeEnDoceBits || cabeDesplazadoDoceBits;
}

bool esDesplazamientoDeMemoria(int64_t desplazamiento) {
    bool cabeConSigno = desplazamiento >= -256 && desplazamiento <= 255;
    bool cabeEscalado = desplazamiento >= 0 && desplazamiento <= 32760 && desplazamiento % 8 == 0;
    return cabeConSigno || cabeEscalado;
}
