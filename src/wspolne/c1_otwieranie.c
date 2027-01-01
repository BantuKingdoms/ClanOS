/* C1 — what opens a file (split from c1_dokument.c in 0.28.5, ADR 0104): the applications of C1 (C1_OTWIERANIE) and the
 * programs in the zones (C1_OTWIERANIE_STREF) for every type. See c1_dokument.h. */
#include "c1_dokument.h"

#define X_PARA(apl_, typ_) { C1_APL_##apl_, C1_TYP_##typ_ },
#define X_STREFA(strefa_, typ_) { C1_PROGRAM_STREFY + C1_STREFA_##strefa_, C1_TYP_##typ_ },
static const struct {
    int program, typ;
} otwieranie[] = { C1_OTWIERANIE(X_PARA) C1_OTWIERANIE_STREF(X_STREFA) C1_OTWIERANIE_W_OSTATECZNOSCI(X_PARA) };
#undef X_PARA
#undef X_STREFA
#define PAR (sizeof otwieranie / sizeof otwieranie[0])
_Static_assert((int)C1_APL_MAKS <= C1_PROGRAM_STREFY, "program: aplikacja i strefa pod jednym numerem");

static int dostepny(int program, uint32_t strefy)
{
    int z = c1_program_strefy(program);
    return z == 0 || (strefy >> (z - 1) & 1);
}

int c1_dok_otwiera(int program, int typ)
{
    if (typ < 1 || typ > C1_TYPY_MAKS)
        return 0;
    if (program == C1_APL_PLIKI)
        return 1;
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].program == program && otwieranie[i].typ == typ)
            return 1;
    return 0;
}

int32_t c1_dok_maska(int typ)
{
    int32_t m = 0;
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].typ == typ && otwieranie[i].program <= C1_APL_MAKS)
            m |= 1 << (otwieranie[i].program - 1);
    return m;
}

int c1_dok_aplikacja(int apl)
{
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].program == apl)
            return apl <= C1_APL_MAKS;
    return 0;
}

int c1_dok_domyslna(int typ)
{
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].typ == typ)
            return otwieranie[i].program;
    return C1_APL_PLIKI;
}

int c1_dok_programy(int typ, uint32_t strefy, int *program)
{
    int n = 0;
    for (size_t i = 0; i < PAR && n < C1_PROGRAMOW_MAKS; i++)
        if (otwieranie[i].typ == typ && dostepny(otwieranie[i].program, strefy))
            program[n++] = otwieranie[i].program;
    return n;
}

int c1_dok_czym_otworzyc(int typ, int ustawienie, uint32_t strefy)
{
    int p[C1_PROGRAMOW_MAKS];
    if (ustawienie != C1_APL_PLIKI && c1_dok_otwiera(ustawienie, typ) && dostepny(ustawienie, strefy))
        return ustawienie;
    return c1_dok_programy(typ, strefy, p) > 0 ? p[0] : 0;
}

int c1_dok_ze_sklepu(int typ)
{
    for (size_t i = 0; i < PAR; i++)
        if (otwieranie[i].typ == typ && c1_strefa_ze_sklepu(c1_program_strefy(otwieranie[i].program)))
            return c1_program_strefy(otwieranie[i].program);
    return 0;
}
