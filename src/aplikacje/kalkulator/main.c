/* C1 Calculator: draws the display and keys and passes mouse and keyboard input to the engine (engine.c).
 * Saves nothing and talks only to the screen service. Sandbox: UID 205, like every application. */
#include <stdio.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "c1_aplikacja.h"
#include "c1_jezyk.h"
#include "c1_klawiatura.h"
#include "c1_log.h"
#include "c1_uslugi.h"
#include "engine.h"

#define TAG "C1-KALKULATOR"
#define MARGIN 16
#define GAP 8
#define DISPLAY_H 104  /* the display: the expression and the number */
#define MEM_H 34    /* the memory row */
#define BUTTON_H 52
#define COLS 4

static struct c1_apl apl;
static struct c1_calculator l;
static int hover = -1;

/* The keys, row by row: label, the engine's key, style. Drawn and clicked from the same rectangles. */
static const struct {
    const char *etykieta;
    int key;
    enum c1_styl_przycisku styl;
} KEYS[] = {
    { "MC", C1_CK_MC, C1_PRZ_ZWYKLY },   { "MR", C1_CK_MR, C1_PRZ_ZWYKLY },  { "M+", C1_CK_MPLUS, C1_PRZ_ZWYKLY },
    { "M−", C1_CK_MMINUS, C1_PRZ_ZWYKLY }, { "C", C1_CK_C, C1_PRZ_ZWYKLY },  { "←", C1_CK_BACK, C1_PRZ_ZWYKLY },
    { "%", '%', C1_PRZ_ZWYKLY },          { "÷", '/', C1_PRZ_ZWYKLY },        { "7", '7', C1_PRZ_CICHY },
    { "8", '8', C1_PRZ_CICHY },           { "9", '9', C1_PRZ_CICHY },         { "×", '*', C1_PRZ_ZWYKLY },
    { "4", '4', C1_PRZ_CICHY },           { "5", '5', C1_PRZ_CICHY },         { "6", '6', C1_PRZ_CICHY },
    { "−", '-', C1_PRZ_ZWYKLY },          { "1", '1', C1_PRZ_CICHY },         { "2", '2', C1_PRZ_CICHY },
    { "3", '3', C1_PRZ_CICHY },           { "+", '+', C1_PRZ_ZWYKLY },        { "±", C1_CK_SIGN, C1_PRZ_CICHY },
    { "0", '0', C1_PRZ_CICHY },           { ",", ',', C1_PRZ_CICHY },         { "=", '=', C1_PRZ_GLOWNY },
};
#define N_KEYS (int)(sizeof KEYS / sizeof KEYS[0])

static struct c1_przycisk buttons[N_KEYS];

static void layout(void)
{
    int32_t w = (apl.szer - 2 * MARGIN - (COLS - 1) * GAP) / COLS, y = C1_OKNO_TYTUL + DISPLAY_H;
    int i;
    for (i = 0; i < N_KEYS; i++) {
        int r = i / COLS, k = i % COLS;
        buttons[i].x = MARGIN + k * (w + GAP);
        buttons[i].y = r == 0 ? y : y + MEM_H + GAP + (r - 1) * (BUTTON_H + GAP);
        buttons[i].w = w;
        buttons[i].h = r == 0 ? MEM_H : BUTTON_H;
        buttons[i].etykieta = KEYS[i].key == ',' && c1_znak_dziesietny() == '.' ? "." : KEYS[i].etykieta;
        buttons[i].styl = KEYS[i].styl;
    }
}

static void draw(struct c1_obraz *o, const struct c1_motyw *m)
{
    char text[64];
    int32_t right = apl.szer - MARGIN - 6, w;
    enum c1_cz cz = C1_CZ_ZEGAR;
    int i;
    layout(); /* the key of the decimal sign: "," or "." (0.28.0) */

    c1_zaokraglony(o, MARGIN, C1_OKNO_TYTUL + 4, (float)(apl.szer - 2 * MARGIN), DISPLAY_H - 16, 12, c1_kolor(m->pole, 255));
    if (l.has_memory)
        c1_tekst(o, C1_CZ_MALA_MOCNA, MARGIN + 12, C1_OKNO_TYTUL + 26, "M", c1_kolor(m->akcent_tekst, 255), 0);
    w = c1_tekst_szer(C1_CZ_MALA, l.expression);
    c1_tekst(o, C1_CZ_MALA, right - w, C1_OKNO_TYTUL + 26, l.expression, c1_kolor(m->tekst3, 255), 0);
    c1_calc_display(&l, text, sizeof text);
    /* the big digits when they fit (and the font has every character: digits, ',', '-', 'e', space) */
    if (l.error != NULL || strspn(text, "0123456789,.- e") != strlen(text) ||
        c1_tekst_szer(cz, text) > apl.szer - 2 * MARGIN - 40)
        cz = l.error != NULL ? C1_CZ_TEKST_MOCNA : C1_CZ_TYTUL;
    w = c1_tekst_szer(cz, text);
    c1_tekst(o, cz, right - w, C1_OKNO_TYTUL + DISPLAY_H - 24, text,
             c1_kolor(l.error != NULL ? m->akcent_tekst : m->tekst, 255), 0);
    for (i = 0; i < N_KEYS; i++)
        c1_przycisk(o, m, &buttons[i], i < COLS ? C1_CZ_MALA_MOCNA : C1_CZ_TYTUL, hover == i,
                    i != 1 || l.has_memory); /* MR only with something in memory */
}

static void press(int k)
{
    char text[64];
    if (!c1_calc_key(&l, k))
        return;
    c1_calc_display(&l, text, sizeof text);
    c1_log(TAG, "klawisz %c → %s", k, text); /* numbers only: what the tests compare */
    c1_apl_odswiez(&apl);
}

static void pointer(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int p = rodzaj == C1_WSK_WYJSCIE ? -1 : c1_przycisk_pod(buttons, N_KEYS, x, y);
    if (p != hover) {
        hover = p;
        c1_apl_odswiez(&apl);
    }
    if (rodzaj == C1_WSK_PUSZCZENIE && przycisk == C1_PRZYCISK_LEWY && p >= 0)
        press(KEYS[p].key);
}

static void on_key(unsigned kod, int wartosc, unsigned mody)
{
    uint32_t z;
    if (wartosc == 0)
        return;
    switch (kod) {
    case KEY_ENTER:
    case KEY_KPENTER:
        press('=');
        return;
    case KEY_BACKSPACE:
        press(C1_CK_BACK);
        return;
    case KEY_ESC:
        press(C1_CK_C);
        return;
    case KEY_DELETE:
        press(C1_CK_CE);
        return;
    default:
        break;
    }
    z = c1_znak_klawisza(kod, mody);
    if (z == 'x' || z == 'X')
        z = '*';
    if (z == ':')
        z = '/';
    if (z > 0 && z < 128)
        press((int)z);
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = C1_APL_KALKULATOR;
    apl.szer = 360;
    apl.wys = C1_OKNO_TYTUL + DISPLAY_H + MEM_H + 5 * (BUTTON_H + GAP) + MARGIN;
    apl.rysuj = draw;
    apl.wskaznik = pointer;
    apl.klawisz = on_key;
    c1_calc_reset(&l);
    layout();
    /* the tests click by this line: the centre of the "7" key, the step to the next column and row */
    c1_log(TAG, "układ: 7 %d,%d co %d w poziomie, %d w pionie", buttons[8].x + buttons[8].w / 2,
           buttons[8].y + buttons[8].h / 2, buttons[9].x - buttons[8].x, buttons[12].y - buttons[8].y);
    c1_apl_uruchom(&apl);
}
