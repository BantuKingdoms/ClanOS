/* C1 nadzorca — the sessions of the zones: their saved format (sesje.h). Pure. */
#include "sesje.h"

#include <string.h>

#include "c1_bytes.h"

void sesje_domyslne(struct sesja s[C1_STREFY_MAKS + 1])
{
    memset(s, 0, (C1_STREFY_MAKS + 1) * sizeof *s);
    for (int nr = 1; nr <= C1_STREFY_MAKS; nr++) {
        const struct c1_strefa_opis *z = c1_strefa(nr);
        s[nr].trwalosc = z->trwalosc;
        s[nr].grafika = z->grafika;
        s[nr].mikrofon = sesje_mikrofon_domyslnie(nr); /* 0.14.0 step 4 (D5): an application from the Sklep — on */
        strncpy(s[nr].nazwa, z->sesja, C1_STREFA_NAZWA_MAKS);
    }
}

int sesje_czytaj(const uint8_t *buf, size_t n, struct sesja s[C1_STREFY_MAKS + 1])
{
    uint32_t ile, i;
    int wziete = 0, z2 = n >= 8 && memcmp(buf, "K1Z2", 4) == 0;
    size_t wpis = z2 ? SESJE_WPIS : SESJE_WPIS_Z1;
    if (n < 8 || (!z2 && memcmp(buf, "K1Z1", 4) != 0) || (ile = c1_read32(buf + 4)) > 64 || n != 8 + (size_t)ile * wpis)
        return -1;
    for (i = 0; i < ile; i++) {
        const uint8_t *w = buf + 8 + (size_t)i * wpis;
        uint32_t nr = c1_read32(w), t = c1_read32(w + 4), cechy = z2 ? c1_read32(w + 8) : 0;
        char nazwa[C1_STREFA_NAZWA_MAKS];
        memcpy(nazwa, w + (z2 ? 12 : 8), sizeof nazwa);
        if (nr < 1 || nr > C1_STREFY_MAKS || !sesja_jest((int)nr)) /* unknown, or a zone without settings */
            continue;
        if (t == C1_STALA || t == C1_JEDNORAZOWA)
            s[nr].trwalosc = (int)t;
        if (z2 && (cechy & ~SESJA_ZNANE) == 0) {
            s[nr].grafika = (cechy & SESJA_GRAFIKA) != 0;
            s[nr].mikrofon = (cechy & SESJA_MIKROFON) != 0;
            s[nr].pytaj = (cechy & SESJA_POBRANE_PYTAJ) != 0;
        }
        if (c1_strefa_nazwa_dobra(nazwa))
            memcpy(s[nr].nazwa, nazwa, sizeof nazwa);
        wziete++;
    }
    return wziete;
}

size_t sesje_zapisz(const struct sesja s[C1_STREFY_MAKS + 1], uint8_t *buf, size_t maks)
{
    uint32_t ile = 0;
    if (maks < 8)
        return 0;
    memcpy(buf, "K1Z2", 4);
    for (int nr = 1; nr <= C1_STREFY_MAKS; nr++) {
        uint8_t *w = buf + 8 + (size_t)ile * SESJE_WPIS;
        if (!sesja_jest(nr) || 8 + (size_t)(ile + 1) * SESJE_WPIS > maks)
            continue;
        c1_write32(w, (uint32_t)nr);
        c1_write32(w + 4, (uint32_t)s[nr].trwalosc);
        c1_write32(w + 8, (s[nr].grafika ? SESJA_GRAFIKA : 0) | (s[nr].mikrofon ? SESJA_MIKROFON : 0) |
                       (s[nr].pytaj ? SESJA_POBRANE_PYTAJ : 0));
        memcpy(w + 12, s[nr].nazwa, C1_STREFA_NAZWA_MAKS);
        ile++;
    }
    c1_write32(buf + 4, ile);
    return 8 + (size_t)ile * SESJE_WPIS;
}
