/* C1 — checking the messages of the graphics broker (0.10.9 step 5, ADR 0049 pkt 7; the split: c1_kom_wew.h): its client
 * ↔ posrednik, what nadzorca tells Ustawienia about the card, the test program's request for a broker. The requests in
 * the window are checked by the broker itself (c1_posrednik.c), after it copied them. */
#include "c1_kom_wew.h"

#include "c1_posrednik.h"
#include "c1_uslugi.h"

static int zasob(uint32_t o)
{
    return o >= 1 && o < C1_POSR_ZASOBY_MAKS;
}

static int rozmiar(int32_t lo, int32_t hi)
{
    uint64_t r = c1_kom_u64(lo, hi);
    return r >= 1 && r <= C1_POSR_BUFOR_MAKS;
}

static int gosc(uint32_t g)
{
    return g >= 1 && g <= C1_POSR_GOSCIE;
}

static int do_posrednika(const struct c1_komunikat *k)
{
    switch (k->typ) {
    case C1_KOM_POSR_OKNO:
        return k->obiekt == 0 && zera(k, 0);
    case C1_KOM_POSR_WSPOLNA:
        return gosc(k->obiekt) && w(k->a, (int32_t)C1_POSR_WSPOLNA_MIN, (int32_t)C1_POSR_WSPOLNA_MAKS) &&
               k->a % 4096 == 0 && zera(k, 1);
    case C1_KOM_POSR_PROSBY:
        return gosc(k->obiekt) && w(k->a, (int32_t)sizeof(struct c1_posr_naglowek), (int32_t)C1_POSR_PROSBY_BAJTY) &&
               k->a % 4 == 0 && w(k->e, 0, (int32_t)C1_POSR_OKNO - k->a) && k->e % 8 == 0 &&
               (k->b == 0 ? k->c == 0 && k->d == 0 : w(k->b, 1, C1_POSR_PIERSCIENIE));
    case C1_KOM_POSR_BLOB:
        return zasob(k->obiekt) && k->a >= 1 && rozmiar(k->b, k->c) && gosc((uint32_t)k->d) && zera(k, 4);
    case C1_KOM_POSR_BUFOR:
    case C1_KOM_POSR_ZWOLNIJ:
        return zasob(k->obiekt) && zera(k, 0);
    case C1_KOM_POSR_PLOT:
        return k->obiekt < C1_POSR_PIERSCIENIE && gosc((uint32_t)k->c) && zera(k, 3);
    case C1_KOM_POSR_GOSC_KONIEC:
        return gosc(k->obiekt) && zera(k, 0);
    default:
        return 0;
    }
}

/* POSR_UMIE: the card's numbers and family only with UMIE, the reason only with NIE. */
static int umie(const struct c1_komunikat *k)
{
    if (k->obiekt != 0 || !w(k->a, C1_POSR_KARTA_BRAK, C1_POSR_KARTA_UMIE))
        return 0;
    if (k->a == C1_POSR_KARTA_NIE   ? !w(k->b, 1, C1_POSR_NIE_MAKS)
        : k->a == C1_POSR_KARTA_UMIE ? !c1_rodzina_kart(k->b)->most
                                     : k->b != 0)
        return 0;
    if (k->a != C1_POSR_KARTA_UMIE)
        return zera(k, 2);
    return w(k->c, 1, 0xffff) && w(k->d, 0, 255) && w(k->e, 0, 0xffffff);
}

static int od_posrednika(const struct c1_komunikat *k)
{
    switch (k->typ) {
    case C1_KOM_POSR_UMIE:
        return umie(k);
    case C1_KOM_POSR_CECHY: /* as many numbers as the family has, any value */
        return k->obiekt >= 1 && k->obiekt <= C1_POSR_RODZINA_MAKS && c1_rodzina_kart((int)k->obiekt)->most &&
               c1_rodzina_kart((int)k->obiekt)->cechy > 0 && zera(k, c1_rodzina_kart((int)k->obiekt)->cechy);
    case C1_KOM_POSR_WYNIK:
        return (k->obiekt == 0 || zasob(k->obiekt)) &&
               (w(k->a, C1_KOM_POSR_OKNO, C1_KOM_POSR_ZWOLNIJ) || k->a == C1_KOM_POSR_GOSC_KONIEC) &&
               w(k->b, C1_POSR_BLAD_MIN, 0) &&
               (k->a == C1_KOM_POSR_PROSBY
                    ? w(k->c, 0, (int32_t)(C1_POSR_PROSBY_BAJTY / 16)) && w(k->d, 0, (int32_t)(C1_POSR_PROSBY_BAJTY / 16)) &&
                          w(k->e, 0, (int32_t)(C1_POSR_PROSBY_BAJTY / 16))
                    : k->c == 0 && k->d == 0 && k->e == 0);
    case C1_KOM_POSR_DMABUF:
        return zasob(k->obiekt) && w(k->a, C1_POSR_MAPA_CACHED, C1_POSR_MAPA_WC) && rozmiar(k->b, k->c) && zera(k, 3);
    case C1_KOM_POSR_PLOT_GOTOWY:
        return k->obiekt < C1_POSR_PIERSCIENIE && gosc((uint32_t)k->c) && zera(k, 3);
    default:
        return 0;
    }
}

/* POSR_KARTA (nadzorca → Ustawienia): the code only with NIE (its reason) and BLAD (an exit code). */
static int karta(const struct c1_komunikat *k)
{
    if (k->obiekt != 0 || !w(k->a, C1_POSR_KARTA_SPRAWDZA, C1_POSR_KARTA_MAKS))
        return 0;
    if (k->a == C1_POSR_KARTA_NIE ? !w(k->b, 1, C1_POSR_NIE_MAKS) : k->a == C1_POSR_KARTA_BLAD ? !w(k->b, 0, 255) : k->b != 0)
        return 0;
    return zera(k, 2);
}

int c1_kom_sprawdz_posrednik(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_POSR_OKNO:
    case C1_KOM_POSR_WSPOLNA:
    case C1_KOM_POSR_PROSBY:
    case C1_KOM_POSR_BLOB:
    case C1_KOM_POSR_BUFOR:
    case C1_KOM_POSR_ZWOLNIJ:
    case C1_KOM_POSR_PLOT:
    case C1_KOM_POSR_GOSC_KONIEC:
        return kier == C1_KIER_DO_POSREDNIKA && do_posrednika(k);
    case C1_KOM_POSR_UMIE:
    case C1_KOM_POSR_CECHY:
    case C1_KOM_POSR_WYNIK:
    case C1_KOM_POSR_DMABUF:
    case C1_KOM_POSR_PLOT_GOTOWY:
        return kier == C1_KIER_OD_POSREDNIKA && od_posrednika(k);
    case C1_KOM_POSR_KARTA:
        return kier == C1_KIER_OD_NADZORCY && karta(k);
    case C1_KOM_TEST_POSREDNIK:
        return kier == C1_KIER_DO_NADZORCY && k->obiekt == 0 && w(k->a, 1, C1_STREFY_MAKS) && w(k->b, 0, 1) && zera(k, 2);
    default:
        return 0;
    }
}
