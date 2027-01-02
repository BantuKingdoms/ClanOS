/* C1 — the catalog of the Sklep (formats 1 and 2). See c1_sklep.h. */
#include "c1_sklep.h"

#include <stdio.h>
#include <string.h>

#include "c1_bytes.h"
#include "c1_komunikat.h"
#include "c1_ogloszenie.h"

/* One entry's rules (both ways): its number not before the one before, a line C1 reads as an image line with nothing
 * after it in a slot (an image in skarbiec stands alone), no NUL inside; format 2: a version, the same zone for another
 * base only. */
static int wpis_dobry(const struct c1_sklep *s, uint32_t i, struct c1_sklep_wpis *w)
{
    uint32_t j;
    if (w->nr == 0 || w->nr > 255 || w->dl == 0 || w->dl > C1_SKLEP_LINIA_MAKS || memchr(w->linia, '\0', w->dl) != NULL)
        return 0;
    if (s->format == 1 && ((i > 0 && w->nr <= s->w[i - 1].nr) || w->wersja != 0 || w->min_c1 != 0))
        return 0;
    if (s->format == 2 && ((i > 0 && w->nr < s->w[i - 1].nr) || w->wersja == 0 || w->wersja > 0xffffffu ||
                           w->min_c1 > 0xffffffu))
        return 0;
    for (j = 0; s->format == 2 && j < i; j++)
        if (s->w[j].nr == w->nr && memcmp(s->w[j].baza, w->baza, 32) == 0)
            return 0;
    w->linia[w->dl] = '\0';
    return c1_obraz_strefy_czytaj(w->linia, w->dl, &w->o) == 0 && w->o.za == 0;
}

/* The header's rules (both ways). */
static int naglowek_dobry(const struct c1_sklep *s)
{
    if (s->podpisano == 0 || (s->flagi & ~C1_SKLEP_FLAGI) != 0)
        return 0;
    if (s->format == 1)
        return s->wersja != 0 && s->wersja <= 0xffffffu && s->n <= C1_SKLEP_MAKS1;
    return s->format == 2 && s->wersja == 0 && s->n <= C1_SKLEP_MAKS && c1_all_zero(s->baza, 32);
}

static size_t dl_wpisu(uint32_t format)
{
    return format == 1 ? C1_SKLEP_WPIS1 : C1_SKLEP_WPIS;
}

/* Entry i from `p`: 0, or -1. */
static int czytaj_wpis(struct c1_sklep *s, uint32_t i, const uint8_t *p)
{
    struct c1_sklep_wpis *w = &s->w[i];
    size_t linia = s->format == 1 ? 8 : 48, wpis = dl_wpisu(s->format);
    w->nr = c1_read32(p);
    if (s->format == 1) {
        w->dl = c1_read32(p + 4);
        memcpy(w->baza, s->baza, 32);
    } else {
        w->wersja = c1_read32(p + 4);
        w->min_c1 = c1_read32(p + 8);
        w->dl = c1_read32(p + 12);
        memcpy(w->baza, p + 16, 32);
    }
    if (w->dl == 0 || w->dl > C1_SKLEP_LINIA_MAKS)
        return -1;
    memcpy(w->linia, p + linia, w->dl);
    return wpis_dobry(s, i, w) && c1_all_zero(p + linia + w->dl, wpis - linia - w->dl) ? 0 : -1;
}

int c1_sklep_czytaj(const uint8_t *b, size_t n, struct c1_sklep *s)
{
    uint32_t i;
    memset(s, 0, sizeof s[0]);
    if (n < C1_SKLEP_NAGLOWEK + 64 || n > C1_SKLEP_BAJTY_MAKS || memcmp(b, "K1K1", 4) != 0)
        goto zle;
    s->format = c1_read32(b + 4);
    s->wersja = c1_read32(b + 8);
    s->n = c1_read32(b + 12);
    s->podpisano = c1_read64(b + 16);
    memcpy(s->klucz_id, b + 24, 8);
    memcpy(s->baza, b + 32, 32);
    s->dl = c1_read32(b + 64);
    s->flagi = c1_read32(b + 68);
    if ((s->format != 1 && s->format != 2) || !naglowek_dobry(s) ||
        s->dl != C1_SKLEP_NAGLOWEK + s->n * dl_wpisu(s->format) || (size_t)s->dl + 64 != n ||
        !c1_all_zero(b + 72, C1_SKLEP_NAGLOWEK - 72))
        goto zle;
    for (i = 0; i < s->n; i++)
        if (czytaj_wpis(s, i, b + C1_SKLEP_NAGLOWEK + (size_t)i * dl_wpisu(s->format)) != 0)
            goto zle;
    return 0;
zle:
    memset(s, 0, sizeof s[0]);
    return -1;
}

static void zapisz_wpis(const struct c1_sklep *s, const struct c1_sklep_wpis *w, uint8_t *p)
{
    c1_write32(p, w->nr);
    if (s->format == 1) {
        c1_write32(p + 4, w->dl);
        memcpy(p + 8, w->linia, w->dl);
        return;
    }
    c1_write32(p + 4, w->wersja);
    c1_write32(p + 8, w->min_c1);
    c1_write32(p + 12, w->dl);
    memcpy(p + 16, w->baza, 32);
    memcpy(p + 48, w->linia, w->dl);
}

size_t c1_sklep_zbuduj(struct c1_sklep *s, uint8_t *b, size_t maks)
{
    uint32_t i;
    size_t dl;
    if ((s->format != 1 && s->format != 2) || !naglowek_dobry(s))
        return 0;
    dl = C1_SKLEP_NAGLOWEK + (size_t)s->n * dl_wpisu(s->format);
    if (maks < dl + 64)
        return 0;
    for (i = 0; i < s->n; i++) {
        if (s->format == 1)
            memcpy(s->w[i].baza, s->baza, 32);
        if (!wpis_dobry(s, i, &s->w[i]))
            return 0;
    }
    memset(b, 0, dl);
    memcpy(b, "K1K1", 4);
    c1_write32(b + 4, s->format);
    c1_write32(b + 8, s->wersja);
    c1_write32(b + 12, s->n);
    c1_write64(b + 16, s->podpisano);
    memcpy(b + 24, s->klucz_id, 8);
    memcpy(b + 32, s->baza, 32);
    c1_write32(b + 64, (uint32_t)dl);
    c1_write32(b + 68, s->flagi);
    for (i = 0; i < s->n; i++)
        zapisz_wpis(s, &s->w[i], b + C1_SKLEP_NAGLOWEK + (size_t)i * dl_wpisu(s->format));
    s->dl = (uint32_t)dl;
    return dl;
}

int c1_sklep_swiezy(const struct c1_sklep *s, uint64_t teraz)
{
    return s->podpisano != 0 && teraz != 0 && /* as c1_ogl_swieze (N4) */
           (s->podpisano <= teraz ? teraz - s->podpisano <= C1_OGL_WAZNE : s->podpisano - teraz <= C1_OGL_PRZED);
}

const struct c1_sklep_wpis *c1_sklep_dla(const struct c1_sklep *s, uint32_t nr, const uint8_t baza[32],
                                         uint32_t wersja_c1, int *inna)
{
    uint32_t i;
    *inna = 0;
    for (i = 0; i < s->n && i < C1_SKLEP_MAKS; i++) {
        if (s->w[i].nr != nr)
            continue;
        if (memcmp(s->w[i].baza, baza, 32) == 0 && s->w[i].min_c1 <= wersja_c1) {
            *inna = 0; /* an entry for another base before it says nothing */
            return &s->w[i];
        }
        *inna = 1;
    }
    return NULL;
}

static int cyfra(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

int c1_sklep_hex(const char *hex, uint8_t b[32])
{
    int i;
    for (i = 0; i < 32; i++) {
        int g = cyfra(hex[2 * i]), d = g < 0 ? -1 : cyfra(hex[2 * i + 1]);
        if (d < 0) {
            memset(b, 0, 32);
            return -1;
        }
        b[i] = (uint8_t)(g << 4 | d);
    }
    return 0;
}

size_t c1_sklep_cel_obrazu(char *t, size_t n, const char *obraz, const struct c1_sklep_wpis *w)
{
    size_t i, m = strnlen(obraz, 33);
    int r;
    if (m == 0 || m > 32)
        return 0;
    for (i = 0; i < m; i++)
        if (!((obraz[i] >= 'a' && obraz[i] <= 'z') || (obraz[i] >= '0' && obraz[i] <= '9') || obraz[i] == '-'))
            return 0;
    for (i = 0; i < 16; i++)
        if (cyfra(w->o.skrot[i]) < 0)
            return 0;
    r = snprintf(t, n, "download/" C1_SKLEP_WYDANIE "/c1-sklep-%s-%.16s.img", obraz, w->o.skrot);
    return r > 0 && (size_t)r < n ? (size_t)r : 0;
}

/* The order of the jobs (nadzorca's sklep.c) makes every stop readable: an update writes the mark first, then the new
 * place's line last; the switch deletes the old line first, then the mark; a rollback the new line first. */
void c1_sklep_miejsca(const int linia[2], int nowy, struct c1_sklep_miejsca *m)
{
    *m = (struct c1_sklep_miejsca){ -1, -1, { 0, 0 }, 0 };
    if (nowy == 0 || nowy == 1) {
        int s = 1 - nowy;
        if (linia[nowy] && linia[s]) { /* downloaded, waits for its first start */
            m->biezace = s, m->nowe = nowy;
            return;
        }
        m->znacznik = 1;
        if (linia[nowy]) /* the switch stopped after the old line went: the new image is the one */
            m->biezace = nowy, m->sprzatac[s] = 1;
        else if (linia[s]) /* the download stopped (or a rollback after the new line went): the old one stays */
            m->biezace = s, m->sprzatac[nowy] = 1;
        else
            m->sprzatac[0] = m->sprzatac[1] = 1;
        return;
    }
    m->znacznik = nowy >= 0; /* a mark of no place: wrong, deleted */
    if (linia[0] || linia[1]) {
        m->biezace = linia[0] ? 0 : 1; /* both without a mark cannot happen: the place 0's stays */
        m->sprzatac[1 - m->biezace] = 1; /* what a switch left of the old place */
    } else {
        m->sprzatac[0] = m->sprzatac[1] = 1;
    }
}

int c1_sklep_spis_mozna(int stan)
{
    return stan == C1_SKARB_TRWALY || stan == C1_SKARB_RAM;
}
