/* C1 — the lists of services and applications (c1_uslugi.h): lookups, and the checks that the numbers
 * in the two lists are what every other part assumes (1..MAKS, each once). */
#include "c1_uslugi.h"

#include <stddef.h>

#include "c1_ikony.h"
#include "c1_jezyk.h"
#include "c1_komunikat.h"

#define X_S(n, profil, uid, program, nazwa, ...) [profil] = { program, nazwa },
#define X_A(n, apl, profil, uid, program, tag, tytul, ...) [profil] = { program, tytul },
#define X_Z(n, nr, profil, uid, obraz, tytul, ...) [profil] = { "strefa", tytul },
#define X_F(n, nr, ...) [C1_PROFIL_FILMY + nr] = { "filmy", TS("Dekoder filmów") },
#define X_P(n, nr, ...) [C1_PROFIL_POSREDNIK + nr] = { "posrednik", TS("Pośrednik grafiki") },
#define X_L(n, nr, ...) [C1_PROFIL_LACZNIK + nr] = { "lacznik", TS("Łącznik sieci") },
static const struct {
    const char *program, *nazwa;
} profile[C1_PROFIL_MAKS + 1] = { C1_SYSTEM(X_S) C1_APLIKACJE(X_A) C1_STREFY(X_Z) C1_STREFY(X_F)
                                                  C1_STREFY(X_P) C1_STREFY(X_L) };

#define X_APL(n, apl, profil, ...) [apl] = profil,
static const int profil_apl[C1_APL_MAKS + 1] = { C1_APLIKACJE(X_APL) };
#define X_UID(n, apl, profil, uid, ...) [apl] = uid,
static const int uid_apl[C1_APL_MAKS + 1] = { C1_APLIKACJE(X_UID) };

/* every number used once and inside 1..MAKS: a gap or a repeat leaves a NULL / 0 entry */
#define X_SPR_S(n, profil, ...) _Static_assert(profil >= 1 && profil <= C1_PROFIL_MAKS, #n ": profil poza 1..MAKS");
#define X_SPR_A(n, apl, profil, ...)                                                                   \
    _Static_assert(apl >= 1 && apl <= C1_APL_MAKS, #n ": numer aplikacji poza 1..MAKS");               \
    _Static_assert(profil >= 1 && profil <= C1_PROFIL_MAKS, #n ": profil poza 1..MAKS");
#define X_SPR_Z(n, nr, profil, uid, obraz, tytul, sesja, pamiec, procesory, ...)                      \
    _Static_assert(nr >= 1 && nr <= C1_STREFY_MAKS, #n ": numer strefy poza 1..MAKS");                 \
    _Static_assert(profil >= 1 && profil <= C1_PROFIL_MAKS, #n ": profil poza 1..MAKS");               \
    _Static_assert(pamiec >= 64 && pamiec <= 3072 && procesory >= 1 && procesory <= C1_STREFA_PROCESORY_MAKS, \
                   #n ": pamięć 64..3072 MiB, procesory 1..C1_STREFA_PROCESORY_MAKS");
#define X_SPR_F(n, nr, ...) _Static_assert(C1_PROFIL_FILMY + nr <= C1_PROFIL_MAKS, #n ": profil dekodera filmów poza 1..MAKS");
C1_SYSTEM(X_SPR_S)
C1_APLIKACJE(X_SPR_A)
C1_STREFY(X_SPR_Z)
C1_STREFY(X_SPR_F)
/* the rows' own profiles before FILMY, each once: their sum is 1 + 2 + … (0.26.0: a repeated or a skipped number does not
 * build — c1_uslugi.h says which one a new row takes) */
#define X_SUMA_S(n, profil, ...) +profil
#define X_SUMA_A(n, apl, profil, ...) +profil
#define X_SUMA_Z(n, nr, profil, ...) +profil
#define X_PRZED_A(n, apl, profil, ...) _Static_assert(profil < C1_PROFIL_NASTEPNY, #n ": profil: następny wolny numer");
#define X_PRZED_Z(n, nr, profil, ...) _Static_assert(profil < C1_PROFIL_NASTEPNY, #n ": profil: następny wolny numer");
C1_APLIKACJE(X_PRZED_A)
C1_STREFY(X_PRZED_Z)
_Static_assert((0 C1_SYSTEM(X_SUMA_S) C1_APLIKACJE(X_SUMA_A) C1_STREFY(X_SUMA_Z)) - C1_PROFIL_FILMY - C1_PROFIL_POSREDNIK ==
                   C1_PROFIL_NASTEPNY * (C1_PROFIL_NASTEPNY - 1) / 2, "profile wierszy: każdy numer raz, bez przerw");
/* the zones' film decoders come right after the profile of FILMY, then POSREDNIK and the zones' graphics brokers (0.10.9 steps 2
 * and 5), then the zones' connectors (0.31.0) — at the end of the numbers */
_Static_assert(C1_PROFIL_LACZNIK + C1_STREFY_MAKS == C1_PROFIL_MAKS, "profile łączników: na końcu numerów");
/* a hundred UIDs for each group (c1_uslugi.h) */
#define X_UID_S(n, profil, uid, ...) _Static_assert(uid >= 100 && uid < 200, #n ": UID usługi 100..199");
#define X_UID_A(n, apl, profil, uid, ...) _Static_assert(uid >= 200 && uid < 300, #n ": UID aplikacji 200..299");
#define X_UID_Z(n, nr, profil, uid, ...) _Static_assert(uid >= 300 && uid < C1_UID_FILMY_STREF, #n ": UID strefy 300..399");
C1_SYSTEM(X_UID_S)
C1_APLIKACJE(X_UID_A)
C1_STREFY(X_UID_Z)
_Static_assert(C1_STREFY_MAKS <= C1_STREFY_GRANICA, "za dużo stref: zbiór stref to bity jednego int32 (c1_uslugi.h)");
_Static_assert(C1_UID_FILMY_STREF + C1_STREFY_MAKS < C1_UID_POSREDNIK_STREF, "UID dekoderów filmów: 401..499");
_Static_assert(C1_UID_POSREDNIK_STREF + C1_STREFY_MAKS < C1_UID_LACZNIK_STREF, "UID pośredników grafiki: 501..599");
_Static_assert(C1_WL_POBRANIA > C1_PROFIL_MAKS && C1_WL_POBRANIA != C1_WL_DOKUMENTY && C1_WL_DO_STREF > C1_WL_POBRANIA,
               "C1_WL_POBRANIA, C1_WL_DO_STREF: poza profilami");
_Static_assert(C1_WL_SYSTEM > C1_PROFIL_MAKS, "właściciel C1_WL_SYSTEM musi być poza numerami profili");

const char *c1_profil_program(int profil)
{
    return profil >= 1 && profil <= C1_PROFIL_MAKS ? profile[profil].program : NULL;
}

const char *c1_profil_nazwa(int profil)
{
    return profil >= 1 && profil <= C1_PROFIL_MAKS ? profile[profil].nazwa : NULL;
}

int c1_apl_profil(int apl)
{
    return apl >= 1 && apl <= C1_APL_MAKS ? profil_apl[apl] : 0;
}

int c1_apl_uid(int apl)
{
    return apl >= 1 && apl <= C1_APL_MAKS ? uid_apl[apl] : 0;
}

#define X_OPIS(n, nr_, profil_, uid_, obraz_, tytul_, sesja_, pamiec_, procesory_, kolor_, trwalosc_, ikona_, log_, menu_, \
               okno_, grafika_, pochodzenie_, baza_, zgody_, zrodlo_, opis_, paczka_)                                   \
    [nr_] = { .nr = nr_, .profil = profil_, .uid = uid_, .obraz = obraz_, .tytul = tytul_, .sesja = sesja_,          \
              .pamiec_mib = pamiec_, .procesory = procesory_, .kolor = kolor_, .trwalosc = C1_##trwalosc_,           \
              .ikona = C1_IK_##ikona_, .log_goscia = log_, .okno = okno_, .grafika = grafika_, .baza = baza_,       \
              .zgody = zgody_, .zrodlo = C1_OBRAZ_##zrodlo_, .opis = opis_, .menu = menu_,         \
              .paczka_mib = paczka_ },
static const struct c1_strefa_opis strefy[C1_STREFY_MAKS + 1] = { C1_STREFY(X_OPIS) };

const struct c1_strefa_opis *c1_strefa(int nr)
{
    return nr >= 1 && nr <= C1_STREFY_MAKS ? &strefy[nr] : NULL;
}

int c1_zgody_slowa(int nr, const char **slowa, int maks)
{
    static const struct {
        unsigned bit;
        const char *slowo;
    } zgody[] = {
#define X_SLOWO(n, bit_, slowo_) { C1_ZGODA_##n, slowo_ },
        C1_ZGODY(X_SLOWO)
#undef X_SLOWO
    };
    const struct c1_strefa_opis *z = c1_strefa(nr);
    int n = 0;
    for (unsigned i = 0; z != NULL && i < sizeof zgody / sizeof zgody[0] && n < maks; i++)
        if (z->zgody & zgody[i].bit)
            slowa[n++] = zgody[i].slowo;
    return n;
}

const struct c1_strefa_opis *c1_strefa_profilu(int profil)
{
    int i;
    for (i = 1; i <= C1_STREFY_MAKS; i++)
        if (strefy[i].profil == profil)
            return &strefy[i];
    return NULL;
}
