#include "c1_okno.h"
#include "c1_opis_klient.h"

#include "c1_jezyk.h"
#include "c1_komunikat.h"

static const struct c1_motyw jasny = {
    .tlo = 0xfaf9f6, .pole = 0xffffff, .linia = 0xe5e2dc, .najechanie = 0xf0eee9, .zaznaczenie = 0xebe8e1,
    .tekst = 0x1f1e1c, .tekst2 = 0x5e5c57, .tekst3 = 0x8d8a84,
    .akcent = 0xbc5a37, .na_akcencie = 0xffffff, .akcent_tekst = 0xa94f30, .panel_alfa = 240,
};
static const struct c1_motyw ciemny = {
    .tlo = 0x262523, .pole = 0x302f2c, .linia = 0x3c3a37, .najechanie = 0x32312e, .zaznaczenie = 0x3a3834,
    .tekst = 0xeeebe5, .tekst2 = 0xaba79f, .tekst3 = 0x7d7a73,
    .akcent = C1_TERAKOTA, .na_akcencie = 0x1f1e1c, .akcent_tekst = 0xe08a6c, .panel_alfa = 240,
};

const struct c1_motyw *c1_motyw(int c)
{
    return c ? &ciemny : &jasny;
}

#define PRZYCISK 28
#define MARGINES_PRZ 8

static unsigned ramka_przyciski = C1_RAMKA_WSZYSTKO; /* one window in a process */

void c1_ramka_przyciski(unsigned przyciski)
{
    ramka_przyciski = przyciski & C1_RAMKA_WSZYSTKO;
}

void c1_ramka_okna(struct c1_obraz *o, const struct c1_motyw *m, const char *tytul, int aktywne, int najechany)
{
    /* the whole image, exactly (ADR 0089: its interface size times the scale is its size in screen px) */
    float w = (float)o->szer * 100.0f / (float)c1_skala(), h = (float)o->wys * 100.0f / (float)c1_skala();
    float bx = w - MARGINES_PRZ - PRZYCISK, by = (C1_OKNO_TYTUL - PRZYCISK) / 2.0f;
    c1_wyczysc(o, 0);
    c1_zaokraglony(o, 0, 0, w, h, C1_OKNO_PROMIEN, c1_kolor(m->tlo, 255));
    c1_obrys(o, 0, 0, w, h, C1_OKNO_PROMIEN, 1.0f, c1_kolor(m->tekst, 26));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, 16, 27, tytul, c1_kolor(aktywne ? m->tekst : m->tekst3, 255), (int32_t)(w - 120));
    if (ramka_przyciski & C1_RAMKA_ZAMKNIJ) {
        if (najechany == C1_TR_ZAMKNIJ)
            c1_zaokraglony(o, bx, by, PRZYCISK, PRZYCISK, 8, c1_kolor(m->najechanie, 255));
        c1_ikona(o, C1_IK_ZAMKNIJ, bx + 6, by + 6, 16, c1_kolor(m->tekst2, 255));
        c1_el(C1_EL_PRZYCISK, "Zamknij", (int32_t)bx, (int32_t)by, PRZYCISK, PRZYCISK, 0);
    }
    if (!(ramka_przyciski & C1_RAMKA_MINIMALIZUJ))
        return;
    bx -= PRZYCISK + 4;
    if (najechany == C1_TR_MINIMALIZUJ)
        c1_zaokraglony(o, bx, by, PRZYCISK, PRZYCISK, 8, c1_kolor(m->najechanie, 255));
    c1_ikona(o, C1_IK_MINIMALIZUJ, bx + 6, by + 6, 16, c1_kolor(m->tekst2, 255));
    c1_el(C1_EL_PRZYCISK, "Minimalizuj", (int32_t)bx, (int32_t)by, PRZYCISK, PRZYCISK, 0);
}

enum c1_trafienie c1_trafienie_ramki(uint32_t szer, uint32_t wys, int32_t x, int32_t y)
{
    int32_t bx = (int32_t)szer - MARGINES_PRZ - PRZYCISK, by = (C1_OKNO_TYTUL - PRZYCISK) / 2;
    if (x < 0 || y < 0 || x >= (int32_t)szer || y >= (int32_t)wys)
        return C1_TR_BRAK;
    if (y >= C1_OKNO_TYTUL)
        return C1_TR_TRESC;
    if (y >= by && y < by + PRZYCISK) {
        if (x >= bx && x < bx + PRZYCISK && (ramka_przyciski & C1_RAMKA_ZAMKNIJ))
            return C1_TR_ZAMKNIJ;
        if (x >= bx - PRZYCISK - 4 && x < bx - 4 && (ramka_przyciski & C1_RAMKA_MINIMALIZUJ))
            return C1_TR_MINIMALIZUJ;
    }
    return C1_TR_TYTUL;
}

void c1_segment(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y, int32_t w, int32_t h,
                const char *const *etykiety, int n, int wybrany, int najechany)
{
    int i;
    float sw;
    if (n <= 0)
        return;
    sw = (float)(w - 8) / (float)n;
    c1_zaokraglony(o, (float)x, (float)y, (float)w, (float)h, 10, c1_kolor(m->zaznaczenie, 255));
    for (i = 0; i < n; i++) {
        float sx = (float)x + 4 + sw * (float)i;
        const char *t = c1_t(etykiety[i]);
        int32_t tw = c1_tekst_szer(C1_CZ_TEKST, t);
        if (i == wybrany) {
            c1_zaokraglony(o, sx, (float)y + 4, sw, (float)h - 8, 6, c1_kolor(m->pole, 255));
            c1_obrys(o, sx, (float)y + 4, sw, (float)h - 8, 6, 1.0f, c1_kolor(m->tekst, 20));
        } else if (i == najechany) {
            c1_zaokraglony(o, sx, (float)y + 4, sw, (float)h - 8, 6, c1_kolor(m->najechanie, 255));
        }
        c1_tekst(o, i == wybrany ? C1_CZ_TEKST_MOCNA : C1_CZ_TEKST, (int32_t)(sx + (sw - (float)tw) / 2),
                 y + h / 2 + 5, t, c1_kolor(i == wybrany ? m->tekst : m->tekst2, 255), 0);
        c1_el(C1_EL_ZAKLADKA, t, (int32_t)sx, y + 4, (int32_t)sw, h - 8, i == wybrany ? C1_EL_WYBRANY : 0);
    }
}

int c1_segment_trafienie(int32_t x, int32_t y, int32_t w, int32_t h, int n, int32_t px, int32_t py)
{
    int32_t i;
    if (n <= 0 || px < x + 4 || px >= x + w - 4 || py < y || py >= y + h)
        return -1;
    i = (px - x - 4) * n / (w - 8);
    return i < n ? (int)i : n - 1;
}

void c1_przelacznik(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y, int wlaczony, int niedostepny)
{
    uint32_t tlo = niedostepny ? c1_kolor(m->linia, 255) : (wlaczony ? c1_kolor(m->akcent, 255) : c1_kolor(m->tekst3, 255));
    c1_zaokraglony(o, (float)x, (float)y, 36, 20, 10, tlo);
    c1_kolo(o, (float)x + (wlaczony ? 26.0f : 10.0f), (float)y + 10, 7, c1_kolor(niedostepny ? m->pole : 0xffffff, 255));
}

void c1_przycisk(struct c1_obraz *o, const struct c1_motyw *m, const struct c1_przycisk *p, enum c1_cz cz, int najechany,
                 int aktywny)
{
    float x = (float)p->x, y = (float)p->y, w = (float)p->w, h = (float)p->h, r = h < 40 ? 9 : 12;
    int32_t tw = c1_tekst_szer(cz, p->etykieta);
    int32_t ty = p->y + p->h / 2 + (cz == C1_CZ_TYTUL ? 9 : 5);
    uint32_t tekst;
    switch (p->styl) {
    case C1_PRZ_GLOWNY:
        c1_zaokraglony(o, x, y, w, h, r, c1_kolor(m->akcent, aktywny ? (najechany ? 230 : 255) : 90));
        tekst = m->na_akcencie;
        break;
    case C1_PRZ_CICHY:
        c1_zaokraglony(o, x, y, w, h, r, c1_kolor(najechany && aktywny ? m->najechanie : m->pole, 255));
        tekst = aktywny ? m->tekst : m->tekst3;
        break;
    case C1_PRZ_NA_KARCIE:
        c1_zaokraglony(o, x, y, w, h, r, c1_kolor(m->tekst, najechany && aktywny ? 26 : 12));
        tekst = aktywny ? m->tekst : m->tekst3;
        break;
    default:
        if (najechany && aktywny)
            c1_zaokraglony(o, x, y, w, h, r, c1_kolor(m->najechanie, 255));
        c1_obrys(o, x, y, w, h, r, 1.0f, c1_kolor(m->tekst, 50));
        tekst = aktywny ? m->tekst : m->tekst3;
        break;
    }
    c1_tekst(o, cz, p->x + (p->w - tw) / 2, ty, p->etykieta, c1_kolor(tekst, 255), 0);
    c1_el(C1_EL_PRZYCISK, p->etykieta, p->x, p->y, p->w, p->h, aktywny ? 0 : C1_EL_NIEDOSTEPNY);
}

int c1_przycisk_pod(const struct c1_przycisk *p, int n, int32_t x, int32_t y)
{
    int i;
    for (i = 0; i < n; i++)
        if (x >= p[i].x && x < p[i].x + p[i].w && y >= p[i].y && y < p[i].y + p[i].h)
            return i;
    return -1;
}

int c1_przewin_wiersze(int32_t *reszta, int32_t d)
{
    int32_t r;
    if ((*reszta > 0 && d < 0) || (*reszta < 0 && d > 0))
        *reszta = 0;
    *reszta += d * C1_WIERSZE_NA_ZABEK;
    r = *reszta / C1_PRZEWIN_ZABEK;
    *reszta -= r * C1_PRZEWIN_ZABEK;
    return (int)r;
}

void c1_suwak(struct c1_obraz *o, const struct c1_motyw *m, float x, float y, float w, int wartosc, int maks, int szary,
              int najechany)
{
    float f = maks > 0 ? w * (float)wartosc / (float)maks : 0.0f;
    c1_zaokraglony(o, x, y - 2, w, 4, 2, c1_kolor(m->tekst, 30));
    c1_zaokraglony(o, x, y - 2, f, 4, 2, c1_kolor(szary ? m->tekst3 : m->akcent, 255));
    c1_cien(o, x + f - 8, y - 8, 16, 16, 8, 1, 4, 70);
    c1_kolo(o, x + f, y, 8, c1_kolor(0xffffff, 255));
    c1_okrag(o, x + f, y, 8, 1.0f, c1_kolor(m->tekst, najechany ? 70 : 30));
}

int c1_suwak_wartosc(float x, float w, int32_t px, int maks)
{
    int v = w > 0 ? (int)(((float)px - x) * (float)maks / w + 0.5f) : 0;
    return v < 0 ? 0 : v > maks ? maks : v;
}
