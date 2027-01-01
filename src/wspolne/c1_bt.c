/* C1 — Bluetooth: the table of the service's clients and the words of the log (c1_bt.h). */
#include "c1_bt.h"

#include <stddef.h>

#include "c1_uslugi.h"

static const struct {
    const char *nazwa;
    int uid, paruje;
} klienci[C1_BT_KLIENT_MAKS + 1] = {
#define C1_X_BT_OPIS(n, nr, uid, nazwa, paruje) [nr] = { nazwa, uid, paruje },
    C1_BT_KLIENCI(C1_X_BT_OPIS)
#undef C1_X_BT_OPIS
};

static int jest(int nr)
{
    return nr >= 1 && nr <= C1_BT_KLIENT_MAKS;
}

const char *c1_bt_klient_nazwa(int nr)
{
    return jest(nr) ? klienci[nr].nazwa : NULL;
}

int c1_bt_klient_uid(int nr)
{
    return jest(nr) ? klienci[nr].uid : -1;
}

int c1_bt_klient_paruje(int nr)
{
    return jest(nr) && klienci[nr].paruje;
}

const char *c1_bt_stan_nazwa(int stan)
{
    /* c1: napis do logu */
    static const char *const nazwy[C1_BT_STAN_MAKS + 1] = { "brak karty", "wyłączony", "włączam", "włączony",
                                                            "wyłączony przełącznikiem komputera", "awaria karty" };
    return stan >= 0 && stan <= C1_BT_STAN_MAKS ? nazwy[stan] : "?";
}
