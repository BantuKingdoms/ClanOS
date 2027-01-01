/* C1 Ustawienia — Dźwięk → Głośność, its part "Mikrofon" (0.13.5 step 1, ADR 0065; the owner's D3: A): which microphone
 * records (Wbudowany / W słuchawkach — the kernel switches to the headset's by itself; the service only says which), its
 * mute and level, and "Powiedz coś": while it is on, the sound service gives us the microphone's level ten times a
 * second (never a sample — Ustawienia's row of C1_DZW_KLIENCI may hear the level only) and the bar moves; meanwhile the
 * top bar shows the sign "mikrofon włączony" (gui, from the service). It stops at a second press, at another tab or
 * section, and with Ustawienia. The log: when it starts and stops, and the loudest level of that test — one number, never
 * levels in time (T4). Part of Ustawienia (ustawienia.h; drawn by dzwiek.c under the volume). */
#include <stdio.h>

#include "c1_dzwiek_klient.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "ustawienia.h"

#define MIK_WIERSZ_Y (MIK_Y + 62)       /* the mute and the level */
#define MIK_PROBA_Y (MIK_WIERSZ_Y + 52) /* "Powiedz coś" and the bar */
#define SUWAK_X (TRESC_X + 52)
#define SUWAK_W 280
#define PASEK_X (TRESC_X + 196)
#define PASEK_W 264

enum { C_WYCISZ = 0, C_SUWAK, C_PROBA };
static int hover = -1, wcisniete = -1, najglosniej;

static struct c1_przycisk przycisk(const struct c1_dzw_polaczenie *dz)
{
    struct c1_przycisk p = { TRESC_X, MIK_PROBA_Y, 180, 36, dz->mik_slucha ? T("Zatrzymaj") : T("Powiedz coś"),
                             dz->mik_slucha ? C1_PRZ_GLOWNY : C1_PRZ_ZWYKLY };
    return p;
}

void mikrofon_rysuj(struct c1_obraz *o, const struct c1_motyw *m, const struct c1_dzw_polaczenie *dz)
{
    struct c1_przycisk p = przycisk(dz);
    int wyc = dz->mik.wyciszony;
    char proc[16];
    c1_prostokat(o, TRESC_X, MIK_Y, PASEK_X + PASEK_W - TRESC_X, 1, c1_kolor(m->tekst, 22));
    c1_tekst(o, C1_CZ_MALA, TRESC_X, MIK_Y + 22, T("Mikrofon"), c1_kolor(m->tekst2, 255), 0);
    if (dz->mik.zrodlo == C1_DZW_ZRODLO_BRAK) {
        c1_tekst(o, C1_CZ_TEKST, TRESC_X, MIK_Y + 46, T("Ta karta dźwiękowa nie ma mikrofonu."), c1_kolor(m->tekst2, 255), 0);
        return;
    }
    c1_tekst(o, C1_CZ_TEKST_MOCNA, TRESC_X, MIK_Y + 46, c1_t(c1_dzw_zrodlo_nazwa(dz->mik.zrodlo)), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_MALA, TRESC_X + 140, MIK_Y + 46, T("Mikrofon słuchawek przejmuje nagrywanie sam."),
             c1_kolor(m->tekst3, 255), 0);
    c1_zaokraglony(o, (float)TRESC_X, (float)MIK_WIERSZ_Y, 36, 36, 18,
                   c1_kolor(wyc ? m->akcent : hover == C_WYCISZ ? m->najechanie : m->pole, 255));
    if (!wyc)
        c1_obrys(o, (float)TRESC_X, (float)MIK_WIERSZ_Y, 36, 36, 18, 1.0f, c1_kolor(m->tekst, 22));
    c1_ikona(o, wyc ? C1_IK_MIKROFON_WYCISZONY : C1_IK_MIKROFON, (float)(TRESC_X + 7), (float)(MIK_WIERSZ_Y + 7), 22,
             c1_kolor(wyc ? m->na_akcencie : m->tekst, 255));
    c1_el(C1_EL_PRZYCISK, "Wycisz mikrofon", TRESC_X, MIK_WIERSZ_Y, 36, 36, wyc ? C1_EL_WYBRANY : 0);
    c1_suwak(o, m, (float)SUWAK_X, (float)(MIK_WIERSZ_Y + 18), SUWAK_W, dz->mik.poziom, C1_DZW_GLOSNOSC_MAKS, wyc,
             hover == C_SUWAK || wcisniete == C_SUWAK);
    c1_el(C1_EL_PRZYCISK, "Poziom mikrofonu", SUWAK_X, MIK_WIERSZ_Y + 6, SUWAK_W, 24, 0);
    snprintf(proc, sizeof proc, "%d %%", dz->mik.poziom);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, SUWAK_X + SUWAK_W + 20, MIK_WIERSZ_Y + 24, proc,
             c1_kolor(wyc ? m->tekst3 : m->tekst, 255), 0);
    c1_przycisk(o, m, &p, C1_CZ_TEKST, hover == C_PROBA, 1);
    /* the bar: how loud the microphone is now (only while "Powiedz coś" is on) */
    c1_zaokraglony(o, (float)PASEK_X, (float)(MIK_PROBA_Y + 15), PASEK_W, 6, 3, c1_kolor(m->tekst, 22));
    if (dz->mik_slucha && dz->mik_poziom > 0)
        c1_zaokraglony(o, (float)PASEK_X, (float)(MIK_PROBA_Y + 15), (float)(PASEK_W * dz->mik_poziom) / 100.0f, 6, 3,
                       c1_kolor(m->akcent, 255));
    c1_el(C1_EL_ZMIENNE, "Pasek poziomu", PASEK_X, MIK_PROBA_Y + 9, PASEK_W, 18, 0);
    if (dz->mik_slucha)
        c1_tekst(o, C1_CZ_MALA, PASEK_X, MIK_PROBA_Y + 40, wyc ? T("Mikrofon jest wyciszony.") : T("Mów: pasek pokazuje, jak głośno."),
                 c1_kolor(m->tekst3, 255), 0);
}

static int pod(const struct c1_dzw_polaczenie *dz, int32_t x, int32_t y)
{
    struct c1_przycisk p = przycisk(dz);
    int32_t dx = x - (TRESC_X + 18), dy = y - (MIK_WIERSZ_Y + 18);
    if (dz->mik.zrodlo == C1_DZW_ZRODLO_BRAK || x < 0)
        return -1;
    if (dx * dx + dy * dy <= 18 * 18)
        return C_WYCISZ;
    if (x >= SUWAK_X - 10 && x <= SUWAK_X + SUWAK_W + 10 && y >= MIK_WIERSZ_Y + 6 && y <= MIK_WIERSZ_Y + 30)
        return C_SUWAK;
    return c1_przycisk_pod(&p, 1, x, y) == 0 ? C_PROBA : -1;
}

/* "Powiedz coś" off: the loudest level of the test into the log (one number). */
void mikrofon_stop(struct c1_dzw_polaczenie *dz)
{
    if (!dz->mik_slucha)
        return;
    c1_dzwk_mik_sluchaj(dz, 0);
    c1_log(TAG, "mikrofon: próba zakończona, najgłośniej %d%%", najglosniej);
}

/* A new level from the service: the loudest of this test, and once — the first time it is over half — a line for the
 * tests ("słychać"). */
void mikrofon_poziom(const struct c1_dzw_polaczenie *dz)
{
    if (dz->mik_poziom > najglosniej) {
        if (najglosniej <= 50 && dz->mik_poziom > 50)
            c1_log(TAG, "mikrofon: słychać (poziom ponad połowę)");
        najglosniej = dz->mik_poziom;
    }
}

static void suwak_do(struct c1_dzw_polaczenie *dz, int32_t x)
{
    int v = c1_suwak_wartosc((float)SUWAK_X, SUWAK_W, x, C1_DZW_GLOSNOSC_MAKS);
    if (v != dz->mik.poziom || dz->mik.wyciszony)
        c1_dzwk_mikrofon(dz, v, 0); /* moving the slider unmutes, as the volume's */
}

/* The pointer over the part (x < 0: elsewhere): 1 when it was on it and something changed (redraw). */
int mikrofon_wskaznik(struct c1_dzw_polaczenie *dz, int rodzaj, int32_t x, int32_t y, int przycisk_)
{
    int c = rodzaj == C1_WSK_WYJSCIE ? -1 : pod(dz, x, y), zmiana = c != hover;
    hover = c;
    if (rodzaj == C1_WSK_WCISNIECIE && przycisk_ == C1_PRZYCISK_LEWY) {
        wcisniete = c;
        if (c == C_SUWAK)
            suwak_do(dz, x);
        zmiana |= c >= 0;
    } else if (rodzaj == C1_WSK_RUCH && wcisniete == C_SUWAK) {
        suwak_do(dz, x);
        zmiana = 1;
    } else if (rodzaj == C1_WSK_PUSZCZENIE && przycisk_ == C1_PRZYCISK_LEWY) {
        if (wcisniete == C_SUWAK) {
            c1_log(TAG, "mikrofon: poziom %d%% (suwak)", dz->mik.poziom);
        } else if (c == C_WYCISZ && wcisniete == C_WYCISZ) {
            c1_dzwk_mikrofon(dz, dz->mik.poziom, !dz->mik.wyciszony);
            c1_log(TAG, "mikrofon: %s", dz->mik.wyciszony ? "wyciszony" : "słychać");
        } else if (c == C_PROBA && wcisniete == C_PROBA) {
            if (dz->mik_slucha) {
                mikrofon_stop(dz);
            } else {
                najglosniej = 0;
                c1_dzwk_mik_sluchaj(dz, 1);
            }
        }
        zmiana |= wcisniete >= 0;
        wcisniete = -1;
    }
    return zmiana;
}
