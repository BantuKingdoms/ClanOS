/* C1 — the frames of a zone's files port (0.11.0 steps 2–5, ADR 0052): reading checked field by field, writing. */
#include "c1_pliki_strefy.h"

#include <string.h>

#include "c1_bytes.h"
#include "c1_schowek.h"

/* Every type of each direction and its layout (the readability rule 5: a new frame is a row). */
static const struct {
    uint16_t typ;
    int od_strefy, uklad;
    uint32_t wynik_maks;           /* C1_PS_U_WYNIK: the largest result; C1_PS_U_NAZWA: the largest dodatek (0: any nr) */
    uint32_t nr_maks, x_min, x_maks, y_maks; /* C1_PS_U_TRZY: the ranges of nr (from 1), x, y (from 0) */
} ramki[] = {
    { C1_PS_ZGLOS, 1, C1_PS_U_NAZWA, 0, 0, 0, 0, 0 },    { C1_PS_DANE, 1, C1_PS_U_BAJTY, 0, 0, 0, 0, 0 },
    { C1_PS_BRAK, 1, C1_PS_U_NR, 0, 0, 0, 0, 0 },        { C1_PS_ODEBRANY, 1, C1_PS_U_WYNIK, 1, 0, 0, 0, 0 },
    { C1_PS_WYSLIJ, 0, C1_PS_U_NR, 0, 0, 0, 0, 0 },      { C1_PS_WYNIK, 0, C1_PS_U_WYNIK, C1_PS_W_MAKS, 0, 0, 0, 0 },
    { C1_PS_PLIK, 0, C1_PS_U_NAZWA, C1_PS_TRYB_MAKS, 0, 0, 0, 0 }, { C1_PS_BAJTY, 0, C1_PS_U_BAJTY, 0, 0, 0, 0, 0 },
    { C1_PS_UPUSC, 0, C1_PS_U_TRZY, 0, C1_PRZ_DO_STREFY_MAKS, 0, C1_PS_POZ_MAKS, C1_PS_POZ_MAKS },
    /* step 5: the clipboard — x = the text's length, y = where it was copied (0 C1, a zone's number) */
    { C1_PS_KOPIA, 1, C1_PS_U_TRZY, 0, C1_PS_NR_MAKS, 1, C1_SCHOWEK_MAKS, 0 },
    { C1_PS_KOPIA_TEKST, 1, C1_PS_U_BAJTY, 0, 0, 0, 0, 0 }, { C1_PS_WKLEJONE, 1, C1_PS_U_NR, 0, 0, 0, 0, 0 },
    { C1_PS_WKLEJ, 0, C1_PS_U_TRZY, 0, C1_PS_NR_MAKS, 1, C1_SCHOWEK_MAKS, C1_STREFY_MAKS },
    { C1_PS_WKLEJ_TEKST, 0, C1_PS_U_BAJTY, 0, 0, 0, 0, 0 },
    /* 0.28.5: a program's window of files */
    { C1_PS_OKNO, 1, C1_PS_U_NAZWA, C1_OKNO_ZAPISZ, 0, 0, 0, 0 }, { C1_PS_MIEJSCE, 0, C1_PS_U_NAZWA, 0, 0, 0, 0, 0 },
    { C1_PS_OKNO_KONIEC, 0, C1_PS_U_WYNIK, C1_OKNO_ODMOWA, 0, 0, 0, 0 },
    /* 0.32.0: the notifications (the VMM checks the text: c1_powiad_czytaj) */
    { C1_PS_POWIAD, 1, C1_PS_U_BAJTY, 0, 0, 0, 0, 0 },   { C1_PS_POWIAD_KONIEC, 1, C1_PS_U_NR, 0, 0, 0, 0, 0 },
    { C1_PS_POWIAD_ODP, 0, C1_PS_U_WYNIK, C1_POWIAD_KLIK, 0, 0, 0, 0 },
};

/* The size, dodatek and the name's length of a C1_PS_U_NAZWA frame of row w. */
static int nazwa_dobra(int w, uint64_t rozmiar, uint32_t dodatek, uint32_t nl)
{
    uint16_t typ = ramki[w].typ;
    int okno = ramki[w].od_strefy ? typ == C1_PS_OKNO : typ == C1_PS_MIEJSCE;
    if (dodatek > (ramki[w].wynik_maks ? ramki[w].wynik_maks : C1_PS_NR_MAKS))
        return 0;
    if (!okno)
        return nl >= 1;
    if (typ == C1_PS_OKNO && ramki[w].od_strefy)
        return rozmiar == 0 && (dodatek == C1_OKNO_OTWORZ ? nl == 0 : dodatek == C1_OKNO_ZAPISZ && nl >= 1);
    return rozmiar == 0 && dodatek == 0 && nl >= 1;
}

/* The three numbers of a C1_PS_U_TRZY frame of row w within its ranges. */
static int trzy_dobre(int w, uint32_t nr, uint32_t x, uint32_t y)
{
    return nr <= ramki[w].nr_maks && x >= ramki[w].x_min && x <= ramki[w].x_maks && y <= ramki[w].y_maks;
}

static int wiersz(uint16_t typ, int od_strefy)
{
    for (size_t i = 0; i < sizeof ramki / sizeof ramki[0]; i++)
        if (ramki[i].typ == typ && ramki[i].od_strefy == (od_strefy != 0))
            return (int)i;
    return -1;
}

int c1_ps_uklad(uint16_t typ, int od_strefy)
{
    int w = wiersz(typ, od_strefy);
    return w < 0 ? 0 : ramki[w].uklad;
}

/* The length of what follows the header for a layout: exact (*min == *maks) or a range. */
static void dlugosc(int uklad, uint32_t *min, uint32_t *maks)
{
    static const uint32_t m[][2] = { [C1_PS_U_NAZWA] = { 17, 17 + C1_PS_NAZWA_MAKS },
                                     [C1_PS_U_BAJTY] = { 4 + 1, 4 + C1_PS_DANE_MAKS },
                                     [C1_PS_U_NR] = { 4, 4 }, [C1_PS_U_WYNIK] = { 8, 8 }, [C1_PS_U_TRZY] = { 12, 12 } };
    *min = m[uklad][0], *maks = m[uklad][1];
}

/* The fields of the whole frame in c->b: 0, or -1 against the rules. */
static int pola(const struct c1_ps_czytnik *c, uint32_t dl, struct c1_ps_ramka *r)
{
    const uint8_t *p = c->b + C1_PS_NAGLOWEK;
    int w;
    memset(r, 0, sizeof *r);
    r->typ = c1_read16(c->b);
    r->nr = c1_read32(p);
    w = wiersz(r->typ, c->od_strefy);
    if (r->nr < 1 || r->nr > C1_PS_NR_MAKS || w < 0)
        return -1;
    if (ramki[w].uklad == C1_PS_U_NAZWA) {
        r->rozmiar = c1_read64(p + 4);
        r->dodatek = c1_read32(p + 12);
        r->nl = p[16];
        if (dl != 17u + r->nl || memchr(p + 17, 0, r->nl) != NULL || !nazwa_dobra(w, r->rozmiar, r->dodatek, r->nl))
            return -1;
        memcpy(r->nazwa, p + 17, r->nl);
    } else if (ramki[w].uklad == C1_PS_U_BAJTY) {
        r->dane = p + 4;
        r->dl = dl - 4;
    } else if (ramki[w].uklad == C1_PS_U_WYNIK) {
        r->wynik = c1_read32(p + 4);
        if (r->wynik > ramki[w].wynik_maks)
            return -1;
    } else if (ramki[w].uklad == C1_PS_U_TRZY) {
        r->x = c1_read32(p + 4);
        r->y = c1_read32(p + 8);
        if (!trzy_dobre(w, r->nr, r->x, r->y))
            return -1;
    }
    return 0;
}

int c1_ps_czytaj(struct c1_ps_czytnik *c, const uint8_t *p, size_t n, size_t *uzyte, struct c1_ps_ramka *r)
{
    uint32_t dl = 0, min, maks, chce;
    size_t ile;
    int uklad;
    *uzyte = 0;
    memset(r, 0, sizeof *r);
    for (;;) {
        chce = C1_PS_NAGLOWEK;
        if (c->n >= C1_PS_NAGLOWEK) {
            dl = c1_read32(c->b + 4);
            if ((uklad = c1_ps_uklad(c1_read16(c->b), c->od_strefy)) == 0 || c1_read16(c->b + 2) != 0)
                return -1;
            dlugosc(uklad, &min, &maks);
            if (dl < min || dl > maks)
                return -1;
            chce = C1_PS_NAGLOWEK + dl;
        }
        if (c->n == chce)
            break;
        if (*uzyte == n)
            return 0;
        ile = chce - c->n < n - *uzyte ? chce - c->n : n - *uzyte;
        memcpy(c->b + c->n, p + *uzyte, ile);
        c->n += (uint32_t)ile;
        *uzyte += ile;
    }
    c->n = 0; /* the next call starts a new frame; r->dane stays valid until then (it is not overwritten before) */
    return pola(c, dl, r) == 0 ? 1 : -1;
}

size_t c1_ps_zapisz(const struct c1_ps_ramka *r, int od_strefy, uint8_t *b, size_t maks)
{
    int w = wiersz(r->typ, od_strefy), u;
    uint32_t min, mx, dl;
    if (w < 0 || r->nr < 1 || r->nr > C1_PS_NR_MAKS)
        return 0;
    u = ramki[w].uklad;
    dlugosc(u, &min, &mx);
    dl = u == C1_PS_U_NAZWA ? 17u + r->nl : u == C1_PS_U_BAJTY ? 4u + r->dl : min;
    if (dl < min || dl > mx || C1_PS_NAGLOWEK + (size_t)dl > maks || (u == C1_PS_U_WYNIK && r->wynik > ramki[w].wynik_maks) ||
        (u == C1_PS_U_NAZWA && (memchr(r->nazwa, 0, r->nl) != NULL || !nazwa_dobra(w, r->rozmiar, r->dodatek, r->nl))) ||
        (u == C1_PS_U_TRZY && !trzy_dobre(w, r->nr, r->x, r->y)) ||
        (u == C1_PS_U_BAJTY && r->dane == NULL))
        return 0;
    c1_write16(b, r->typ);
    c1_write16(b + 2, 0);
    c1_write32(b + 4, dl);
    c1_write32(b + 8, r->nr);
    if (u == C1_PS_U_NAZWA) {
        c1_write64(b + 12, r->rozmiar);
        c1_write32(b + 20, r->dodatek);
        b[24] = r->nl;
        memcpy(b + 25, r->nazwa, r->nl);
    } else if (u == C1_PS_U_BAJTY) {
        memmove(b + 12, r->dane, r->dl);
    } else if (u == C1_PS_U_WYNIK) {
        c1_write32(b + 12, r->wynik);
    } else if (u == C1_PS_U_TRZY) {
        c1_write32(b + 12, r->x);
        c1_write32(b + 16, r->y);
    }
    return C1_PS_NAGLOWEK + (size_t)dl;
}
