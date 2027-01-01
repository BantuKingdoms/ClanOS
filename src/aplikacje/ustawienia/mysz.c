/* C1 Ustawienia — Mysz: the mouse's speed and, under it, the touchpad (0.30.0, ADR 0115): its own speed and four switches.
 * All of the touchpad is one setting (C1_UST_GLADZIK, bits C1_GLADZIK_*); ekran applies it at once. The section is the
 * same with or without a touchpad: ekran does not say whether the computer has one. Part of Ustawienia (ustawienia.h). */
#include "c1_jezyk.h"
#include "c1_log.h"
#include "ustawienia.h"

#define PREDKOSC_W (SEG_W + 60)
#define GLADZIK_Y (seg_y() + 84)  /* "Gładzik", its baseline */
#define GL_SEG_Y (GLADZIK_Y + 16)
#define PRZEL_Y (GL_SEG_Y + SEG_H + 24)
#define PRZEL_KROK 48

static const char *const predkosci[] = { TS("Wolno"), TS("Średnio"), TS("Szybko") };
static const struct {
    const char *nazwa, *opis;
    int bit; /* the switch is on while the bit is off */
} przelaczniki[] = {
    { TS("Stuknięcie klika"), TS("jeden palec: lewy przycisk, dwa: prawy"), C1_GLADZIK_BEZ_STUKNIEC },
    { TS("Treść idzie za palcami"), TS("palce w górę przewijają w dół strony"), C1_GLADZIK_ODWROTNIE },
    { TS("Przewijanie z rozpędem"), TS("toczy się jeszcze chwilę, gdy puścisz"), C1_GLADZIK_BEZ_ROZPEDU },
    { TS("Gesty trzema palcami"), TS("w górę: okna, w dół: pulpit, w bok: następne okno"), C1_GLADZIK_BEZ_GESTOW },
};
#define N_PRZEL (int)(sizeof przelaczniki / sizeof przelaczniki[0])
enum { P_MYSZ = 0, P_GLADZIK = 10, P_PRZEL = 20 }; /* + which one */

static int hover = -1;

static int gladzik(void)
{
    return apl.k.ustawienia[C1_UST_GLADZIK];
}

void mysz_rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    naglowek(o, m, T("Mysz"));
    c1_segment(o, m, TRESC_X, seg_y(), PREDKOSC_W, SEG_H, predkosci, 3, apl.k.ustawienia[C1_UST_MYSZ] - 1,
               hover >= P_MYSZ && hover < P_MYSZ + 3 ? hover - P_MYSZ : -1);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, TRESC_X, GLADZIK_Y, T("Gładzik"), c1_kolor(m->tekst, 255), 0);
    c1_segment(o, m, TRESC_X, GL_SEG_Y, PREDKOSC_W, SEG_H, predkosci, 3, (gladzik() & C1_GLADZIK_PREDKOSC) - 1,
               hover >= P_GLADZIK && hover < P_GLADZIK + 3 ? hover - P_GLADZIK : -1);
    for (int i = 0; i < N_PRZEL; i++) {
        int32_t y = PRZEL_Y + i * PRZEL_KROK;
        int wl = (gladzik() & przelaczniki[i].bit) == 0;
        c1_przelacznik(o, m, TRESC_X, y + 6, wl, 0);
        c1_el(C1_EL_PRZYCISK, przelaczniki[i].nazwa, TRESC_X, y + 2, 36, 28, wl ? C1_EL_WYBRANY : 0);
        c1_tekst(o, C1_CZ_TEKST, TRESC_X + 48, y + 14, c1_t(przelaczniki[i].nazwa), c1_kolor(m->tekst, 255), 0);
        c1_tekst(o, C1_CZ_MALA, TRESC_X + 48, y + 32, c1_t(przelaczniki[i].opis), c1_kolor(m->tekst2, 255), 0);
    }
}

static int pod(int32_t x, int32_t y)
{
    int s;
    if (x < 0)
        return -1;
    if ((s = c1_segment_trafienie(TRESC_X, seg_y(), PREDKOSC_W, SEG_H, 3, x, y)) >= 0)
        return P_MYSZ + s;
    if ((s = c1_segment_trafienie(TRESC_X, GL_SEG_Y, PREDKOSC_W, SEG_H, 3, x, y)) >= 0)
        return P_GLADZIK + s;
    for (int i = 0; i < N_PRZEL; i++)
        if (x >= TRESC_X && x < apl.szer - 16 && y >= PRZEL_Y + i * PRZEL_KROK && y < PRZEL_Y + i * PRZEL_KROK + 40)
            return P_PRZEL + i;
    return -1;
}

int mysz_najechanie(int32_t x, int32_t y)
{
    int h = pod(x, y), zmiana = h != hover;
    hover = h;
    return zmiana;
}

int mysz_klik(int32_t x, int32_t y)
{
    int c = pod(x, y), klucz = C1_UST_GLADZIK, wartosc = gladzik();
    if (c < 0)
        return 0;
    if (c >= P_PRZEL)
        wartosc ^= przelaczniki[c - P_PRZEL].bit;
    else if (c >= P_GLADZIK)
        wartosc = (wartosc & ~C1_GLADZIK_PREDKOSC) | (c - P_GLADZIK + 1);
    else
        klucz = C1_UST_MYSZ, wartosc = c - P_MYSZ + 1;
    c1_log(TAG, "zmiana ustawienia %d → %d", klucz, wartosc);
    c1_wyslij(&apl.k, c1_komunikat_nowy(C1_KOM_USTAW, 0, klucz, wartosc, 0, 0, 0));
    return 1;
}
