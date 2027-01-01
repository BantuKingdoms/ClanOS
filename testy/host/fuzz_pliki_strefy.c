/* libFuzzer harness for the zone's files port frames (0.11.0 step 2, ADR 0052): the input is what a hostile zone sends
 * (bit 0 of the first byte: from C1 instead), given in parts whose sizes the input chooses. A frame taken must follow
 * the rules: a number in range, a name without NUL and of its length, bytes within the frame and the limit; written
 * again it reads back the same. */
#include <stdlib.h>
#include <string.h>

#include "c1_pliki_strefy.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static struct c1_ps_czytnik c, c2;
static uint8_t b[C1_PS_RAMKA_MAKS];

static void znowu(const struct c1_ps_ramka *r, int od_strefy)
{
    struct c1_ps_ramka o;
    size_t n = c1_ps_zapisz(r, od_strefy, b, sizeof b), u;
    memset(&c2, 0, sizeof c2);
    c2.od_strefy = od_strefy;
    if (n == 0 || c1_ps_czytaj(&c2, b, n, &u, &o) != 1 || u != n || o.typ != r->typ || o.nr != r->nr ||
        o.rozmiar != r->rozmiar || o.dodatek != r->dodatek || o.wynik != r->wynik || o.nl != r->nl || strcmp(o.nazwa, r->nazwa) != 0 || o.dl != r->dl)
        abort();
}

/* The rules of a frame with a name: only a program that opens a file gives none (0.28.5: OKNO); a request of a window
 * and its place have no size. */
static int nazwa_wedlug_regul(const struct c1_ps_ramka *r, int od_strefy)
{
    int okno = od_strefy && r->typ == C1_PS_OKNO, miejsce = !od_strefy && r->typ == C1_PS_MIEJSCE;
    if (strlen(r->nazwa) != r->nl || r->dodatek > C1_PS_NR_MAKS)
        return 0;
    if (okno && r->dodatek != C1_OKNO_OTWORZ && r->dodatek != C1_OKNO_ZAPISZ)
        return 0;
    if ((r->nl == 0) != (okno && r->dodatek == C1_OKNO_OTWORZ))
        return 0;
    return !(okno || miejsce) || (r->rozmiar == 0 && (okno || r->dodatek == 0));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    size_t od = 1, u;
    struct c1_ps_ramka r;
    if (size < 2)
        return 0;
    memset(&c, 0, sizeof c);
    c.od_strefy = !(data[0] & 1);
    while (od < size) {
        size_t po = 1 + data[od] % 97u, ile;
        od++;
        ile = size - od < po ? size - od : po;
        for (;;) {
            int w = c1_ps_czytaj(&c, data + od, ile, &u, &r);
            if (u > ile)
                abort();
            od += u, ile -= u;
            if (w < 0)
                return 0;
            if (w == 0)
                break;
            int u = c1_ps_uklad(r.typ, c.od_strefy);
            if (r.nr < 1 || r.nr > C1_PS_NR_MAKS || u == 0 ||
                (u == C1_PS_U_NAZWA && !nazwa_wedlug_regul(&r, c.od_strefy)) ||
                (u == C1_PS_U_BAJTY && (r.dl < 1 || r.dl > C1_PS_DANE_MAKS)) || r.wynik > C1_PS_W_MAKS)
                abort();
            znowu(&r, c.od_strefy);
        }
    }
    return 0;
}
