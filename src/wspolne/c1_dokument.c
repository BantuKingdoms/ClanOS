/* C1 — files of the user: names, types, the entry layout (0.8.0, ADR 0029). See c1_dokument.h. */
#include "c1_dokument.h"

#include <stdlib.h>
#include <string.h>

#include "c1_bytes.h"
#include "c1_uslugi.h"

void c1_dok_wpis_zapisz(const struct c1_dok_wpis *w, uint8_t b[C1_DOK_WPIS_BAJTY])
{
    memset(b, 0, C1_DOK_WPIS_BAJTY);
    c1_write32(b, w->id);
    c1_write32(b + 4, w->rodzic);
    b[8] = w->rodzaj;
    b[9] = w->typ;
    b[10] = w->pochodzenie;
    b[11] = w->tworca;
    c1_write32(b + 12, w->generacja);
    c1_write64(b + 16, w->rozmiar);
    c1_write64(b + 24, (uint64_t)w->utworzono);
    c1_write64(b + 32, (uint64_t)w->zmieniono);
    c1_write64(b + 40, (uint64_t)w->kosz);
    memcpy(b + 48, w->nazwa, strnlen(w->nazwa, C1_DOK_NAZWA - 1));
}

int c1_dok_wpis_czytaj(const uint8_t b[C1_DOK_WPIS_BAJTY], struct c1_dok_wpis *w)
{
    size_t n = strnlen((const char *)b + 48, C1_DOK_NAZWA), i;
    memset(w, 0, sizeof *w);
    w->id = c1_read32(b);
    w->rodzic = c1_read32(b + 4);
    w->rodzaj = b[8];
    w->typ = b[9];
    w->pochodzenie = b[10];
    w->tworca = b[11];
    w->generacja = c1_read32(b + 12);
    w->rozmiar = c1_read64(b + 16);
    w->utworzono = (int64_t)c1_read64(b + 24);
    w->zmieniono = (int64_t)c1_read64(b + 32);
    w->kosz = (int64_t)c1_read64(b + 40);
    for (i = n; i < C1_DOK_NAZWA; i++)
        if (b[48 + i] != 0)
            n = C1_DOK_NAZWA; /* bytes after the NUL: refused below */
    if (w->id < C1_DOK_PIERWSZY || w->id > C1_DOK_ID_MAKS || w->rodzic < 1 || w->rodzic > C1_DOK_ID_MAKS ||
        w->rodzic == w->id || (w->rodzic < C1_DOK_PIERWSZY && w->rodzic > C1_FOLDERY_MAKS) ||
        (w->rodzaj != C1_DOK_PLIK && w->rodzaj != C1_DOK_FOLDER) || !c1_poch_dobre(w->pochodzenie) ||
        w->tworca < 1 || w->tworca > C1_PROFIL_MAKS || w->rozmiar > C1_DOK_MAKS_BAJTY || w->utworzono < 0 ||
        w->zmieniono < 0 || w->kosz < 0 || n >= C1_DOK_NAZWA || !c1_dok_nazwa_poprawna((const char *)b + 48, n) ||
        (w->rodzaj == C1_DOK_PLIK ? w->typ < 1 || w->typ > C1_TYPY_MAKS
                                  : w->typ != 0 || w->rozmiar != 0 || w->generacja != 0)) {
        memset(w, 0, sizeof *w);
        return -1;
    }
    memcpy(w->nazwa, b + 48, n);
    return 0;
}

void c1_dok_lista_naglowek(int n, uint32_t w_koszu, uint8_t buf[C1_DOK_LISTA_NAGL])
{
    memcpy(buf, "K1D1", 4);
    c1_write32(buf + 4, (uint32_t)n);
    c1_write32(buf + 8, w_koszu);
    c1_write32(buf + 12, 0);
}

size_t c1_dok_lista_zapisz(const struct c1_dok_wpis *w, int n, uint32_t w_koszu, uint8_t *buf)
{
    int i;
    c1_dok_lista_naglowek(n, w_koszu, buf);
    for (i = 0; i < n; i++)
        c1_dok_wpis_zapisz(&w[i], buf + C1_DOK_LISTA_NAGL + (size_t)i * C1_DOK_WPIS_BAJTY);
    return C1_DOK_LISTA_NAGL + (size_t)n * C1_DOK_WPIS_BAJTY;
}

static int mniejszy(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

int c1_dok_lista_czytaj(const uint8_t *buf, size_t dl, struct c1_dok_wpis *w, int maks, uint32_t *w_koszu)
{
    static uint32_t numery[C1_DOK_MAKS];
    uint32_t n;
    int i;
    if (dl < C1_DOK_LISTA_NAGL || memcmp(buf, "K1D1", 4) != 0 || c1_read32(buf + 12) != 0)
        return -1;
    n = c1_read32(buf + 4);
    if (n > C1_DOK_MAKS || (int)n > maks || dl != C1_DOK_LISTA_NAGL + (size_t)n * C1_DOK_WPIS_BAJTY ||
        c1_read32(buf + 8) > C1_DOK_MAKS)
        return -1;
    for (i = 0; i < (int)n; i++) {
        if (c1_dok_wpis_czytaj(buf + C1_DOK_LISTA_NAGL + (size_t)i * C1_DOK_WPIS_BAJTY, &w[i]) != 0)
            return -1;
        numery[i] = w[i].id;
    }
    qsort(numery, n, sizeof numery[0], mniejszy); /* numbers unique: sorted, no two neighbours equal (16 384 entries) */
    for (i = 1; i < (int)n; i++)
        if (numery[i] == numery[i - 1])
            return -1;
    *w_koszu = c1_read32(buf + 8);
    return (int)n;
}

const char *c1_folder_nazwa(uint32_t nr)
{
#define X_NAZWA(n, nr_, nazwa, ...) case nr_: return nazwa;
    switch (nr) {
        C1_FOLDERY(X_NAZWA)
    default:
        return NULL;
    }
#undef X_NAZWA
}

int c1_typ_rodzina(int typ)
{
#define X_RODZ(n, nr_, nazwa, ik, rodzina) case nr_: return rodzina;
    switch (typ) {
        C1_TYPY(X_RODZ)
    default:
        return 0;
    }
#undef X_RODZ
}

int c1_dok_przed(const struct c1_dok_wpis *w, const struct c1_dok_wpis *v)
{
    size_t i;
    if (w->rodzaj != v->rodzaj)
        return w->rodzaj == C1_DOK_FOLDER;
    for (i = 0; w->nazwa[i] && v->nazwa[i]; i++) {
        unsigned a = (unsigned char)w->nazwa[i], b = (unsigned char)v->nazwa[i];
        a = a >= 'A' && a <= 'Z' ? a + 32 : a;
        b = b >= 'A' && b <= 'Z' ? b + 32 : b;
        if (a != b)
            return a < b;
    }
    return w->nazwa[i] == 0 && v->nazwa[i] != 0;
}

const char *c1_rodzina_nazwa(int rodzina)
{
#define X_NAZWA(n, nr_, nazwa) case nr_: return nazwa;
    switch (rodzina) {
        C1_RODZINY(X_NAZWA)
    default:
        return NULL;
    }
#undef X_NAZWA
}

const char *c1_typ_nazwa(int typ)
{
#define X_NAZWA(n, nr_, nazwa, ...) case nr_: return nazwa;
    switch (typ) {
        C1_TYPY(X_NAZWA)
    default:
        return "Plik";
    }
#undef X_NAZWA
}

/* 0.11.0 step 2 (D3: A): the origin of a zone — the row's "skąd" and its session's name as C1 gives it. */
#define X_POCH_STREFY(n, nr_, profil, uid, obraz, tytul, sesja, pamiec, procesory, kolor, trwalosc, ikona, log, menu, okno, \
                      grafika, skad, ...)                                                                                \
    [nr_] = sizeof(sesja) > 1 ? skad " · " sesja : skad,
static const char *const poch_stref[C1_STREFY_MAKS + 1] = { C1_STREFY(X_POCH_STREFY) };
#undef X_POCH_STREFY

const char *c1_poch_nazwa(int poch)
{
#define X_NAZWA(n, nr_, nazwa) case nr_: return nazwa;
    switch (poch) {
        C1_POCHODZENIA(X_NAZWA)
    default:
        return c1_poch_strefy(poch) ? poch_stref[c1_poch_strefy(poch)] : "";
    }
#undef X_NAZWA
}
