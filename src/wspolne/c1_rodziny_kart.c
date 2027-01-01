/* C1 — the families of graphics cards (c1_rodziny_kart.h). */
#include "c1_rodziny_kart.h"

#include <stddef.h>
#include <string.h>

static const struct c1_rodzina_kart WIERSZE[C1_POSR_RODZINA_MAKS + 1] = {
    [0] = { .sterownik = "?", .producent = "?" },
#define X_R(n, nr_, sterownik_, producent_, pci_, most_, sila_, pliki_, kontekst_, cechy_, filmy_, warstwa_, odczyt_, pomiar_)   \
    [nr_] = { nr_, sterownik_, producent_, pci_, C1_KARTY_##most_, sila_, C1_KARTY_##pliki_, kontekst_, cechy_, filmy_,        \
              warstwa_, odczyt_, pomiar_ },
    C1_RODZINY_KART(X_R)
#undef X_R
};
/* A served family has a context type in Mesa (else the guest's driver would not know the bridge), a message's room for its
 * numbers and a place among 1..MAKS. */
#define X_S(n, nr_, s_, p_, pci_, most_, sila_, pliki_, kontekst_, cechy_, ...)                                                   \
    _Static_assert((nr_) >= 1 && (nr_) <= C1_POSR_RODZINA_MAKS && (sila_) > 0 && (cechy_) >= 0 &&                          \
                       (cechy_) <= C1_POSR_CECHY_MAKS && (C1_KARTY_##most_ == 0 || (kontekst_) != 0), "C1_RODZINY_KART: " #n);
C1_RODZINY_KART(X_S)
#undef X_S

const struct c1_rodzina_kart *c1_rodzina_kart(int nr)
{
    return &WIERSZE[nr >= 1 && nr <= C1_POSR_RODZINA_MAKS ? nr : 0];
}

const struct c1_rodzina_kart *c1_rodzina_sterownika(const char *sterownik)
{
    for (int i = 1; sterownik != NULL && i <= C1_POSR_RODZINA_MAKS; i++)
        if (strcmp(sterownik, WIERSZE[i].sterownik) == 0)
            return &WIERSZE[i];
    return &WIERSZE[0];
}

int c1_producent_kart(unsigned pci)
{
    for (int i = 1; i <= C1_POSR_RODZINA_MAKS; i++)
        if (WIERSZE[i].pci == pci)
            return 1;
    return 0;
}
