/* C1 Muzyka — the player at the bottom of the window (0.17.5, ADR 0084): on the left the track played (its title, its
 * performer and album), in the middle ⏮ ⏯ ⏭ and the progress bar (what is decoded already shows lighter; a click or a
 * drag moves to that place — within what is decoded), on the right the quality badge of the file and what it is
 * ("FLAC · 24 bity · 96 kHz"). The badge — the owner's wish, as Apple Music shows it: "Lossless" (lossless, 16 bits and
 * more), "Hi-Res Lossless" (24 bits and more above 48 kHz; C1_MUZ_JAKOSCI) — says what the file is, the details too; a file
 * above 48 kHz the card plays lower: "96 → 48 kHz" (0.30.0, ADR 0118), and why, over the player, while the pointer is there.
 * A message (an error of the track, no sound card) floats above the player. Part of Muzyka (muzyka.h). */
#include <stdio.h>

#include "c1_dzwiek.h"
#include "c1_jezyk.h"
#include "c1_opis_klient.h"
#include "muzyka.h"

#define SRODEK (SZER / 2)
#define PRZYCISKI_Y (ODTW_Y + 38)
#define KROK 60                           /* from ⏯ to ⏮ and ⏭ */
#define GRAJ_R 22
#define POSTEP_X (SRODEK - POSTEP_W / 2)
#define POSTEP_W (SZER - 600)
#define POSTEP_Y (ODTW_Y + 80)

#define JAKOSC_X (SZER - 24 - 220)       /* the badge and the details on the right */
#define JAKOSC_W 220

enum { B_POPRZEDNI, B_GRAJ, B_NASTEPNY, B_POSTEP, B_JAKOSC, N_B };
static int nad = -1, wcisniety = -1;
static int ciagnie;      /* the progress bar is held */
static int32_t ciagnie_x;

/* ---- the badge ---- */

int32_t odznaka_szer(int jakosc, int mala)
{
    const char *t = c1_muz_jakosc_nazwa(jakosc);
    return t == NULL ? 0 : c1_tekst_szer(mala ? C1_CZ_MALA : C1_CZ_MALA_MOCNA, t) + (mala ? 16 : 20);
}

/* "Hi-Res Lossless" on the accent, "Lossless" outlined — top-left at x, y */
void odznaka(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y, int jakosc, int mala)
{
    const char *t = c1_muz_jakosc_nazwa(jakosc);
    int32_t w = odznaka_szer(jakosc, mala), h = mala ? 20 : 24;
    enum c1_cz cz = mala ? C1_CZ_MALA : C1_CZ_MALA_MOCNA;
    if (t == NULL)
        return;
    if (jakosc == C1_MUZ_JAKOSC_HIRES) {
        c1_zaokraglony(o, (float)x, (float)y, (float)w, (float)h, (float)h / 2, c1_kolor(m->akcent, 255));
        c1_tekst(o, cz, x + (mala ? 8 : 10), y + h / 2 + 5, t, c1_kolor(m->na_akcencie, 255), 0);
    } else {
        c1_obrys(o, (float)x + 0.5f, (float)y + 0.5f, (float)w - 1, (float)h - 1, (float)h / 2, 1.0f,
                 c1_kolor(m->tekst2, 160));
        c1_tekst(o, cz, x + (mala ? 8 : 10), y + h / 2 + 5, t, c1_kolor(m->tekst2, 255), 0);
    }
}

/* ---- the buttons ---- */

static void znak_kroku(struct c1_obraz *o, float cx, float cy, int naprzod, uint32_t kolor)
{
    float s = naprzod ? 1.0f : -1.0f;
    c1_trojkat(o, cx - 6 * s, cy - 8, cx - 6 * s, cy + 8, cx + 5 * s, cy, kolor);
    c1_zaokraglony(o, naprzod ? cx + 5 : cx - 7.5f, cy - 8, 2.5f, 16, 1.0f, kolor);
}

static void przycisk(struct c1_obraz *o, const struct c1_motyw *m, int b, int jest)
{
    float cx = (float)(SRODEK + (b - B_GRAJ) * KROK), cy = (float)PRZYCISKI_Y;
    uint32_t a = jest ? 255 : 90;
    if (b == B_GRAJ) {
        c1_kolo(o, cx, cy, GRAJ_R, c1_kolor(m->akcent, jest ? (nad == b ? 230 : 255) : 90));
        if (g_stan == G_GRA || g_stan == G_LADUJE) {
            c1_zaokraglony(o, cx - 7, cy - 8, 4.5f, 16, 1.5f, c1_kolor(m->na_akcencie, 255));
            c1_zaokraglony(o, cx + 2.5f, cy - 8, 4.5f, 16, 1.5f, c1_kolor(m->na_akcencie, 255));
        } else {
            c1_trojkat(o, cx - 5, cy - 9, cx - 5, cy + 9, cx + 10, cy, c1_kolor(m->na_akcencie, 255));
        }
        c1_el(C1_EL_PRZYCISK, g_stan == G_GRA || g_stan == G_LADUJE ? "Wstrzymaj" : "Odtwórz", (int32_t)cx - GRAJ_R,
              (int32_t)cy - GRAJ_R, 2 * GRAJ_R, 2 * GRAJ_R, jest ? 0 : C1_EL_NIEDOSTEPNY);
        return;
    }
    if (nad == b && jest)
        c1_kolo(o, cx, cy, 18, c1_kolor(m->najechanie, 255));
    znak_kroku(o, cx, cy, b == B_NASTEPNY, c1_kolor(m->tekst, a));
    c1_el(C1_EL_PRZYCISK, b == B_NASTEPNY ? "Następny" : "Poprzedni", (int32_t)cx - 18, (int32_t)cy - 18, 36, 36,
          jest ? 0 : C1_EL_NIEDOSTEPNY);
}

static int dostepny(int b)
{
    switch (b) {
    case B_GRAJ: return n_utworow > 0 && g_stan != G_LADUJE;
    case B_JAKOSC: return 0; /* nothing to press: it only says how the track plays */
    case B_POSTEP: return (g_stan == G_GRA || g_stan == G_PAUZA) && graj_dlugosc() > 0;
    default: return g_id != 0 && pozycja_utworu(g_id) >= 0;
    }
}

/* ---- the progress bar ---- */

static uint64_t ramka_z_x(int32_t x)
{
    double u = (double)(x - POSTEP_X) / POSTEP_W;
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    return (uint64_t)(u * (double)graj_dlugosc());
}

static void postep(struct c1_obraz *o, const struct c1_motyw *m)
{
    uint64_t dl = graj_dlugosc(), poz = ciagnie ? ramka_z_x(ciagnie_x) : graj_pozycja();
    float z = dl > 0 ? (float)((double)graj_zdekodowane() / (double)dl) : 0, p = dl > 0 ? (float)((double)poz / (double)dl) : 0;
    float x = (float)POSTEP_X, y = (float)POSTEP_Y, w = (float)POSTEP_W;
    char t[16];
    z = z > 1 ? 1 : z;
    p = p > 1 ? 1 : p;
    c1_zaokraglony(o, x, y - 2, w, 4, 2, c1_kolor(m->linia, 255));
    if (dl > 0) {
        c1_zaokraglony(o, x, y - 2, w * z, 4, 2, c1_kolor(m->tekst3, 110));
        c1_zaokraglony(o, x, y - 2, w * p, 4, 2, c1_kolor(m->akcent, 255));
        if (nad == B_POSTEP || ciagnie)
            c1_kolo(o, x + w * p, y, 6, c1_kolor(m->akcent, 255));
    }
    c1_muz_czas((uint32_t)(poz * 1000 / graj_hz()), t, sizeof t);
    if (g_id == 0 || dl == 0)
        snprintf(t, sizeof t, "0:00");
    c1_tekst(o, C1_CZ_MALA, POSTEP_X - 14 - c1_tekst_szer(C1_CZ_MALA, t), POSTEP_Y + 5, t, c1_kolor(m->tekst2, 255), 0);
    c1_muz_czas((uint32_t)(dl * 1000 / graj_hz()), t, sizeof t);
    if (g_id == 0 || dl == 0)
        snprintf(t, sizeof t, "0:00");
    c1_tekst(o, C1_CZ_MALA, POSTEP_X + POSTEP_W + 14, POSTEP_Y + 5, t, c1_kolor(m->tekst2, 255), 0);
    c1_el(C1_EL_ZMIENNE, "Postęp", POSTEP_X - 60, POSTEP_Y - 10, POSTEP_W + 120, 20, 0);
}

/* ---- the track ---- */

static void utwor_grany(struct c1_obraz *o, const struct c1_motyw *m)
{
    const struct utwor *u = g_id != 0 ? utwor(g_id) : NULL;
    const struct c1_muz_opis *op = graj_opis();
    char t[C1_DOK_NAZWA], linia[2 * C1_MUZ_TEKST + 8];
    int32_t szer = POSTEP_X - 60 - 24;
    if (u == NULL) {
        c1_tekst(o, C1_CZ_TEKST, 24, ODTW_Y + 46, T("Nic nie gra"), c1_kolor(m->tekst3, 255), szer);
        return;
    }
    c1_tekst(o, C1_CZ_TEKST_MOCNA, 24, ODTW_Y + 40, muz_tytul(u, t, sizeof t), c1_kolor(m->tekst, 255), szer);
    snprintf(linia, sizeof linia, "%s  ·  %s", muz_wykonawca(u), muz_album(u));
    c1_tekst(o, C1_CZ_MALA, 24, ODTW_Y + 62, linia, c1_kolor(m->tekst2, 255), szer);
    c1_el(C1_EL_ZMIENNE, "utwór", 24, ODTW_Y + 22, szer, 46, 0);
    if (op == NULL && u->stan == U_OPISANY)
        op = &u->o;
    if (op != NULL) {
        int j = c1_muz_jakosc(op);
        int32_t w = odznaka_szer(j, 0), prawy = JAKOSC_X + JAKOSC_W;
        int powod;
        muz_szczegoly(op, graj_karta(&powod), linia, sizeof linia);
        if (w > 0)
            odznaka(o, m, prawy - w, ODTW_Y + 24, j, 0);
        c1_tekst(o, C1_CZ_MALA, prawy - c1_tekst_szer(C1_CZ_MALA, linia), ODTW_Y + 70, linia, c1_kolor(m->tekst2, 255), 0);
        c1_el(C1_EL_ZMIENNE, "jakość", JAKOSC_X, ODTW_Y + 22, JAKOSC_W, 54, 0);
    }
}

/* How a file above 48 kHz plays now, in a sentence (the pointer over the quality); NULL: nothing to say. */
static const char *o_czestotliwosci(void)
{
    const struct c1_muz_opis *op = graj_opis();
    int powod;
    uint32_t gra = graj_karta(&powod);
    if (op == NULL || op->czestotliwosc <= C1_MUZ_CZESTOTLIWOSC || gra == 0)
        return NULL;
    if (gra == op->czestotliwosc)
        return T("Karta gra w częstotliwości pliku, bez przeliczania.");
    switch (powod) {
    case C1_DZW_HZ_GLOSNIKI: return T("Pełną częstotliwość pliku słychać w słuchawkach na kablu.");
    case C1_DZW_HZ_EFEKTY: return T("Pełna częstotliwość pliku gra bez korektora i Clan Spatial Audio.");
    case C1_DZW_HZ_KARTA: return T("Karta dźwiękowa nie gra w częstotliwości tego pliku.");
    default: return T("Plik jest długi albo ma ponad 192 kHz, więc C1 gra go w niższej częstotliwości.");
    }
}

static void wiadomosc(struct c1_obraz *o, const struct c1_motyw *m)
{
    const char *opis = nad == B_JAKOSC ? o_czestotliwosci() : NULL, *tekst = opis != NULL ? opis : komunikat;
    int32_t w;
    if (tekst == NULL)
        return;
    w = c1_tekst_szer(C1_CZ_MALA, tekst) + 32;
    c1_cien(o, (float)(SZER - w) / 2, (float)(ODTW_Y - 48), (float)w, 32, 16, 2, 8, 40);
    c1_zaokraglony(o, (float)(SZER - w) / 2, (float)(ODTW_Y - 48), (float)w, 32, 16, c1_kolor(m->pole, 255));
    c1_obrys(o, (float)(SZER - w) / 2, (float)(ODTW_Y - 48), (float)w, 32, 16, 1.0f, c1_kolor(m->linia, 255));
    c1_tekst(o, C1_CZ_MALA, (SZER - w) / 2 + 16, ODTW_Y - 27, tekst,
             c1_kolor(opis != NULL ? m->tekst : m->akcent_tekst, 255), 0);
}

void odtwarzacz_rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    wiadomosc(o, m);
    /* the player: a field under the list, the window's rounded corners at the bottom */
    c1_zaokraglony(o, 1, (float)ODTW_Y, (float)(SZER - 2), ODTW_H - 1, C1_OKNO_PROMIEN - 1, c1_kolor(m->pole, 255));
    c1_prostokat(o, 1, ODTW_Y, SZER - 2, ODTW_H / 2, c1_kolor(m->pole, 255));
    c1_prostokat(o, 1, ODTW_Y, SZER - 2, 1, c1_kolor(m->linia, 255));
    for (int b = B_POPRZEDNI; b <= B_NASTEPNY; b++)
        przycisk(o, m, b, dostepny(b));
    postep(o, m);
    utwor_grany(o, m);
}

static int pod(int32_t x, int32_t y)
{
    for (int b = B_POPRZEDNI; b <= B_NASTEPNY; b++) {
        int32_t dx = x - (SRODEK + (b - B_GRAJ) * KROK), dy = y - PRZYCISKI_Y, r = b == B_GRAJ ? GRAJ_R : 18;
        if (dx * dx + dy * dy <= r * r)
            return b;
    }
    if (x >= POSTEP_X - 8 && x < POSTEP_X + POSTEP_W + 8 && y >= POSTEP_Y - 10 && y < POSTEP_Y + 10)
        return B_POSTEP;
    if (x >= JAKOSC_X && x < JAKOSC_X + JAKOSC_W && y >= ODTW_Y + 16 && y < ODTW_Y + 80)
        return B_JAKOSC;
    return -1;
}

static void wykonaj(int b)
{
    if (!dostepny(b))
        return;
    if (b == B_GRAJ)
        graj_pauza();
    else if (b != B_POSTEP)
        graj_krok(b == B_NASTEPNY ? 1 : -1);
    c1_apl_odswiez(&apl);
}

int odtwarzacz_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int b = rodzaj == C1_WSK_WYJSCIE ? -1 : pod(x, y);
    if (b != nad) {
        nad = b;
        c1_apl_odswiez(&apl);
    }
    if (ciagnie && rodzaj == C1_WSK_RUCH) {
        ciagnie_x = x;
        c1_apl_odswiez(&apl);
    }
    if (ciagnie && (rodzaj == C1_WSK_WYJSCIE || (rodzaj == C1_WSK_PUSZCZENIE && przycisk == C1_PRZYCISK_LEWY))) {
        ciagnie = 0;
        if (rodzaj == C1_WSK_PUSZCZENIE) /* seeking once, where it was let go: one new stream, not one each move */
            graj_przewin(ramka_z_x(x));
        c1_apl_odswiez(&apl);
        return 1;
    }
    if (przycisk == C1_PRZYCISK_LEWY && rodzaj == C1_WSK_WCISNIECIE) {
        wcisniety = b;
        if (b == B_POSTEP && dostepny(b)) {
            ciagnie = 1;
            ciagnie_x = x;
        }
    } else if (przycisk == C1_PRZYCISK_LEWY && rodzaj == C1_WSK_PUSZCZENIE) {
        if (b >= 0 && b == wcisniety)
            wykonaj(b);
        wcisniety = -1;
    }
    return b >= 0 || y >= ODTW_Y;
}
