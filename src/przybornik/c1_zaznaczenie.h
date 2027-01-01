/* C1 przybornik — the selection of many entries (0.8.2 step 6, L24): a click selects one, Ctrl+click adds or takes
 * away one, Shift+click selects from the last one clicked (the anchor) to this one in the order shown (with Ctrl: adds
 * that range), Ctrl+A — everything shown. Entries by number (c1_dokument.h); the order shown is the caller's.
 * Pure functions — host test testy/host/test_przeciaganie.c. */
#ifndef C1_ZAZNACZENIE_H
#define C1_ZAZNACZENIE_H

#include <stdint.h>

#include "c1_dokument.h"

#define C1_ZAZN_MAKS C1_DOK_MAKS

struct c1_zaznaczenie {
    uint32_t id[C1_ZAZN_MAKS];
    int n;
    uint32_t kotwica; /* the entry Shift+click counts from (0: none) */
};

void c1_zazn_wyczysc(struct c1_zaznaczenie *z);
void c1_zazn_jeden(struct c1_zaznaczenie *z, uint32_t id);    /* a click: only this one (0: none) */
void c1_zazn_przelacz(struct c1_zaznaczenie *z, uint32_t id); /* Ctrl+click */
/* Shift+click on `id`: from the anchor to `id` in `kolejnosc` (n entries in the order shown); `dodaj` (Ctrl+Shift):
 * to what is selected already. Without an anchor shown: like a click. */
void c1_zazn_zakres(struct c1_zaznaczenie *z, const uint32_t *kolejnosc, int n, uint32_t id, int dodaj);
void c1_zazn_wszystko(struct c1_zaznaczenie *z, const uint32_t *kolejnosc, int n); /* Ctrl+A */
int c1_zazn_jest(const struct c1_zaznaczenie *z, uint32_t id);
/* Only entries for which `jest` says 1 stay (the list changed: gone, or shown elsewhere now); how many stay. */
int c1_zazn_przytnij(struct c1_zaznaczenie *z, int (*jest)(uint32_t id));
/* The row key `kod` goes to from row `teraz` (-1: none) of `n`, `widac` of them on view at once: ↑ ↓ PgUp PgDn Home
 * End. -1: not such a key, or nowhere to go. */
int c1_zazn_wiersz_klawisza(unsigned kod, int teraz, int n, int widac);

#endif
