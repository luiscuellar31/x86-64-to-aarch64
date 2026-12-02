#include "instrucciones_excluidas.hpp"
#include "texto.hpp"
#include <vector>

// Mnemonicos conocidos de x86-64 que el subconjunto excluye, agrupados por el motivo.
struct FamiliaExcluida {
    std::vector<std::string> mnemonicos;
    std::string categoria;
    std::string sugerencia;
};

static const std::string kSoloEnterosEscalares =
    "el subconjunto solo traduce operaciones enteras de 64 bits sobre registros generales";

static const std::vector<FamiliaExcluida> kFamiliasExcluidas = {
    {{"ja", "jae", "jb", "jbe", "jna", "jnae", "jnb", "jnbe", "jc", "jnc"},
     "Salto sin signo",
     "solo se traducen los saltos con signo je, jne, jl, jle, jg y jge; los saltos sin signo "
     "dependen del acarreo, que AArch64 define al reves que x86-64"},
    {{"jz", "jnz"},
     "Alias de un salto soportado",
     "escriba je en lugar de jz y jne en lugar de jnz"},
    {{"inc", "dec"},
     "Aritmetica fuera del subconjunto",
     "escriba 'add reg, 1' en lugar de inc y 'sub reg, 1' en lugar de dec"},
    {{"imul", "mul", "idiv", "div", "neg", "not", "lea", "test", "adc", "sbb"},
     "Aritmetica fuera del subconjunto",
     "la aritmetica y la logica soportadas son add, sub, and, or, xor y cmp"},
    {{"shl", "shr", "sar", "sal", "rol", "ror"},
     "Desplazamiento o rotacion",
     "no hay reglas de traduccion para desplazamientos ni rotaciones"},
    {{"global", "extern", "section", "segment", "default", "bits", "align", "db", "dw", "dd", "dq"},
     "Directiva de ensamblador",
     "elimine la directiva: el traductor solo recibe instrucciones y etiquetas"},
    {{"fld", "fld1", "fldz", "fst", "fstp", "fild", "fist", "fistp", "fadd", "faddp", "fsub", "fsubp",
      "fmul", "fmulp", "fdiv", "fdivp", "fxch", "fcom", "fcomi", "fucomi", "fchs", "fabs", "fsqrt", "finit"},
     "x87 (coma flotante)",
     kSoloEnterosEscalares},
    {{"movaps", "movups", "movapd", "movupd", "movss", "movsd", "movdqa", "movdqu", "movd", "movq",
      "addss", "addsd", "addps", "addpd", "subss", "subsd", "mulss", "mulsd", "divss", "divsd",
      "xorps", "xorpd", "pxor", "sqrtsd", "comisd", "ucomisd", "cvtsi2sd", "cvttsd2si"},
     "SSE (coma flotante y SIMD)",
     kSoloEnterosEscalares}
};

static bool empiezaCon(const std::string& texto, const std::string& prefijo) {
    return texto.compare(0, prefijo.size(), prefijo) == 0;
}

// Indica si algun operando nombra un registro de la familia dada, por ejemplo "ymm" en ymm0.
static bool usaRegistroDeFamilia(const Instruccion& instruccion, const std::string& prefijoDeRegistro) {
    for (size_t indice = 0; indice < instruccion.cantidadOperandos(); ++indice) {
        if (empiezaCon(aMinusculas(instruccion.operando(indice).valor), prefijoDeRegistro)) {
            return true;
        }
    }
    return false;
}

AyudaDeDiagnostico explicarInstruccionExcluida(const Instruccion& instruccion) {
    const std::string& mnemonico = instruccion.mnemonico;

    // Los registros vectoriales delatan la familia aunque el mnemonico no este en ninguna lista.
    bool usaRegistrosAVX = usaRegistroDeFamilia(instruccion, "ymm") || usaRegistroDeFamilia(instruccion, "zmm");
    bool usaRegistrosXmm = usaRegistroDeFamilia(instruccion, "xmm");
    // Las instrucciones AVX llevan el prefijo v: vaddps, vmovaps.
    bool esFormaAVX = empiezaCon(mnemonico, "v") && usaRegistrosXmm;
    if (usaRegistrosAVX || esFormaAVX) {
        return {"AVX (SIMD)", kSoloEnterosEscalares};
    }
    if (usaRegistrosXmm) {
        return {"SSE (coma flotante y SIMD)", kSoloEnterosEscalares};
    }

    for (const FamiliaExcluida& familia : kFamiliasExcluidas) {
        for (const std::string& mnemonicoDeFamilia : familia.mnemonicos) {
            if (mnemonico == mnemonicoDeFamilia) {
                return {familia.categoria, familia.sugerencia};
            }
        }
    }

    // cmove, cmovne, cmovl...: una instruccion por cada condicion.
    if (empiezaCon(mnemonico, "cmov")) {
        return {"Movimiento condicional", "use un salto condicional seguido de mov"};
    }

    return {"Mnemonico desconocido",
            "revise la ortografia; las instrucciones soportadas son mov, add, sub, and, or, xor, cmp, "
            "jmp, je, jne, jl, jle, jg, jge, push, pop, call y ret"};
}
