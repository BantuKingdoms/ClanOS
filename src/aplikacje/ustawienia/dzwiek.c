/* C1 Ustawienia — Dźwięk (0.12.0 step 2): where the sound goes now (Głośniki / Słuchawki — the card says what is in the
 * headphone jack, it switches by itself), the mute and the volume of that output, "Odtwórz próbę". Ustawienia is a steering
 * client of the sound service like gui (przybornik c1_dzwiek_klient — one way for both): its channel comes from nadzorca
 * on fd 4 (DZWIEK_KANAL; again after the service starts anew). gui remembers the volume (D5): it hears every change.
 * 0.12.3 step 2: two tabs, "Głośność" (the above) and "Korektor" (korektor.c); the row "Korektor" of gui's popover opens
 * the second (nadzorca's USTAWIENIA_MIEJSCE). Step 3: the third, "Clan Spatial Audio" (przestrzen.c). Part of Ustawienia
 * (ustawienia.h). 0.13.5 step 1 (D3: A): the part "Mikrofon" under the volume (mikrofon.c) — the note under "Odtwórz
 * próbę" gave it its place. */
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#include "c1_dzwiek_klient.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "ustawienia.h"

#define DZW_Y (ZAKLADKI_Y + 50)  /* 0.12.3 step 2: the content under the tabs (as Sieć's) */
#define DZW_ZAKLADKI_W 450       /* step 3: three tabs, "Clan Spatial Audio" the longest */
#define WIERSZ_Y (DZW_Y + 64)    /* the mute and the slider */
#define SUWAK_X (TRESC_X + 52)
#define SUWAK_W 280
#define PROBA_Y (WIERSZ_Y + 64)

static struct c1_dzw_polaczenie dz = C1_DZW_POLACZENIE_START(TAG);
static int hover = -1, wcisniete = -1, zakladka, hover_zakladki = -1;
enum { C_WYCISZ = 0, C_SUWAK, C_PROBA };
enum { Z_GLOSNOSC = 0, Z_KOREKTOR = 1, Z_PRZESTRZEN = 2, Z_ILE }; /* the tabs (0.12.3 steps 2–3) */
static const char *const zakladki[Z_ILE] = { TS("Głośność"), TS("Korektor"), "Clan Spatial Audio" };

static struct c1_przycisk przycisk_proby(void)
{
    struct c1_przycisk p = { TRESC_X, PROBA_Y, 180, 36, T("Odtwórz próbę"), C1_PRZ_ZWYKLY };
    return p;
}

void dzwiek_kanal(int fd)
{
    c1_dzwk_kanal(&dz, fd);
    apl.kanaly[3].fd = dz.fd >= 0 && fcntl(dz.fd, F_SETFL, O_NONBLOCK) == 0 ? dz.fd : -1;
    c1_apl_odswiez(&apl);
}

void dzwiek_dane(void)
{
    int r = c1_dzwk_odbierz(&dz);
    if (r & C1_DZWK_KONIEC)
        apl.kanaly[3].fd = -1; /* nadzorca gives the next one */
    if (r & C1_DZWK_POZIOM) /* 0.13.5: the microphone's level (only while "Powiedz coś" is on) */
        mikrofon_poziom(&dz);
    if (r & (C1_DZWK_GRA | C1_DZWK_PROBA)) /* step 4: frames taken — redraw only when "Posłuchaj" changed its band */
        r = (r & ~C1_DZWK_GRA) | (przestrzen_gra(&dz) && zakladka == Z_PRZESTRZEN ? C1_DZWK_GRA : 0);
    if (r && sekcja == S_DZWIEK)
        c1_apl_odswiez(&apl);
}

static void bez_karty(struct c1_obraz *o, const struct c1_motyw *m)
{
    const char *t = dz.karta == C1_DZW_KARTA_SZUKA ? T("Szukam karty dźwiękowej…")
                    : dz.karta == C1_DZW_KARTA_BRAK ? T("Ten komputer nie ma karty dźwiękowej.")
                                                    : T("Karta dźwiękowa przestała grać.");
    c1_tekst(o, C1_CZ_TEKST, TRESC_X, seg_y() + 20, t, c1_kolor(m->tekst2, 255), 0);
}

void dzwiek_rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    struct c1_przycisk p = przycisk_proby();
    char proc[16];
    naglowek(o, m, T("Dźwięk"));
    if (dz.karta != C1_DZW_KARTA_JEST) {
        bez_karty(o, m);
        return;
    }
    c1_segment(o, m, TRESC_X, ZAKLADKI_Y, DZW_ZAKLADKI_W, ZAKLADKI_H, zakladki, Z_ILE, zakladka, hover_zakladki);
    if (zakladka == Z_KOREKTOR) {
        korektor_rysuj(o, m, &dz);
        return;
    }
    if (zakladka == Z_PRZESTRZEN) {
        przestrzen_rysuj(o, m, &dz);
        return;
    }
    c1_tekst(o, C1_CZ_MALA, TRESC_X, DZW_Y + 14, T("Wyjście"), c1_kolor(m->tekst2, 255), 0);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, TRESC_X, DZW_Y + 38, c1_t(c1_dzw_wyjscie_nazwa(dz.wyjscie)), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_MALA, TRESC_X + 120, DZW_Y + 38, T("Słuchawki przejmują dźwięk same po podłączeniu."),
             c1_kolor(m->tekst3, 255), 0);
    c1_zaokraglony(o, (float)TRESC_X, (float)WIERSZ_Y, 36, 36, 18,
                   c1_kolor(dz.wyciszone ? m->akcent : hover == C_WYCISZ ? m->najechanie : m->pole, 255));
    if (!dz.wyciszone)
        c1_obrys(o, (float)TRESC_X, (float)WIERSZ_Y, 36, 36, 18, 1.0f, c1_kolor(m->tekst, 22));
    c1_ikona(o, (enum c1_ikona)c1_dzwk_ikona(&dz), (float)(TRESC_X + 7), (float)(WIERSZ_Y + 7), 22,
             c1_kolor(dz.wyciszone ? m->na_akcencie : m->tekst, 255));
    c1_el(C1_EL_PRZYCISK, "Wycisz", TRESC_X, WIERSZ_Y, 36, 36, dz.wyciszone ? C1_EL_WYBRANY : 0);
    c1_suwak(o, m, (float)SUWAK_X, (float)(WIERSZ_Y + 18), SUWAK_W, dz.glosnosc, C1_DZW_GLOSNOSC_MAKS, dz.wyciszone,
             hover == C_SUWAK || wcisniete == C_SUWAK);
    c1_el(C1_EL_PRZYCISK, "Głośność", SUWAK_X, WIERSZ_Y + 6, SUWAK_W, 24, 0);
    snprintf(proc, sizeof proc, "%d %%", dz.glosnosc);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, SUWAK_X + SUWAK_W + 20, WIERSZ_Y + 24, proc,
             c1_kolor(dz.wyciszone ? m->tekst3 : m->tekst, 255), 0);
    c1_przycisk(o, m, &p, C1_CZ_TEKST, hover == C_PROBA, !dz.gra);
    mikrofon_rysuj(o, m, &dz);
}

static int pod(int32_t x, int32_t y)
{
    struct c1_przycisk p = przycisk_proby();
    int32_t dx = x - (TRESC_X + 18), dy = y - (WIERSZ_Y + 18);
    if (dz.karta != C1_DZW_KARTA_JEST || x < 0)
        return -1;
    if (dx * dx + dy * dy <= 18 * 18)
        return C_WYCISZ;
    if (x >= SUWAK_X - 10 && x <= SUWAK_X + SUWAK_W + 10 && y >= WIERSZ_Y + 6 && y <= WIERSZ_Y + 30)
        return C_SUWAK;
    return c1_przycisk_pod(&p, 1, x, y) == 0 ? C_PROBA : -1;
}

static void suwak_do(int32_t x)
{
    int v = c1_suwak_wartosc((float)SUWAK_X, SUWAK_W, x, C1_DZW_GLOSNOSC_MAKS);
    if (v != dz.glosnosc || dz.wyciszone)
        c1_dzwk_glosnosc(&dz, v, 0, C1_DZW_WYJSCIE_BRAK); /* moving the slider unmutes */
}

/* 0.12.3 steps 2–3: the tabs; 1 = handled (the pointer was on them, or the tab Korektor or Clan Spatial Audio has it) */
static int zakladki_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk, int *zmiana)
{
    int z = rodzaj == C1_WSK_WYJSCIE || x < 0 || dz.karta != C1_DZW_KARTA_JEST
                ? -1
                : c1_segment_trafienie(TRESC_X, ZAKLADKI_Y, DZW_ZAKLADKI_W, ZAKLADKI_H, Z_ILE, x, y);
    *zmiana = z != hover_zakladki;
    hover_zakladki = z;
    if (z >= 0 && rodzaj == C1_WSK_PUSZCZENIE && przycisk == C1_PRZYCISK_LEWY && z != zakladka) {
        zakladka = z;
        mikrofon_stop(&dz); /* 0.13.5: the test of the microphone is on Głośność only */
        c1_log(TAG, "dźwięk: zakładka %s", zakladki[z]);
        if (z == Z_KOREKTOR)
            korektor_pokazany(&dz);
        if (z == Z_PRZESTRZEN)
            przestrzen_pokazany(&dz);
        hover = wcisniete = -1;
        *zmiana = 1;
    }
    if (z >= 0 && rodzaj != C1_WSK_RUCH)
        return 1;
    if (zakladka == Z_KOREKTOR) {
        *zmiana |= korektor_wskaznik(&dz, rodzaj, dz.karta == C1_DZW_KARTA_JEST ? x : -1, y, przycisk);
        return 1;
    }
    if (zakladka == Z_PRZESTRZEN) {
        *zmiana |= przestrzen_wskaznik(&dz, rodzaj, dz.karta == C1_DZW_KARTA_JEST ? x : -1, y, przycisk);
        return 1;
    }
    return 0;
}

int dzwiek_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int zz, c, zmiana;
    if (zakladki_wskaznik(rodzaj, x, y, przycisk, &zz))
        return zz;
    if (mikrofon_wskaznik(&dz, rodzaj, x, y, przycisk))
        zz = 1; /* 0.13.5: the part "Mikrofon" (its own controls; never under the volume's) */
    c = rodzaj == C1_WSK_WYJSCIE ? -1 : pod(x, y);
    zmiana = c != hover || zz;
    hover = c;
    if (rodzaj == C1_WSK_WCISNIECIE && przycisk == C1_PRZYCISK_LEWY) {
        wcisniete = c;
        if (c == C_SUWAK)
            suwak_do(x);
        zmiana = 1;
    } else if (rodzaj == C1_WSK_RUCH && wcisniete == C_SUWAK) {
        suwak_do(x);
        zmiana = 1;
    } else if (rodzaj == C1_WSK_PUSZCZENIE && przycisk == C1_PRZYCISK_LEWY) {
        if (wcisniete == C_SUWAK)
            c1_log(TAG, "dźwięk: głośność %d%% (suwak)", dz.glosnosc);
        else if (c == C_WYCISZ && wcisniete == C_WYCISZ)
            c1_dzwk_glosnosc(&dz, dz.glosnosc, !dz.wyciszone, C1_DZW_WYJSCIE_BRAK);
        else if (c == C_PROBA && wcisniete == C_PROBA)
            c1_dzwk_proba(&dz, C1_DZWK_NUTY);
        zmiana |= wcisniete >= 0;
        wcisniete = -1;
    }
    return zmiana;
}

void dzwiek_miejsce(int miejsce)
{
    zakladka = miejsce == C1_UST_MIEJSCE_PRZESTRZEN ? Z_PRZESTRZEN : Z_KOREKTOR;
    ustawienia_pokaz(S_DZWIEK);
}

void dzwiek_klawisz(unsigned kod, int wartosc, unsigned mody)
{
    if (zakladka == Z_PRZESTRZEN && dz.karta == C1_DZW_KARTA_JEST && przestrzen_klawisz(&dz, kod, wartosc, mody))
        c1_apl_odswiez(&apl);
}

void dzwiek_ukryty(void)
{
    mikrofon_stop(&dz);
}

void dzwiek_pokazany(void)
{
    hover = wcisniete = hover_zakladki = -1;
    if (zakladka == Z_KOREKTOR)
        korektor_pokazany(&dz);
    if (zakladka == Z_PRZESTRZEN)
        przestrzen_pokazany(&dz);
    c1_log(TAG, "dźwięk: karta %d, wyjście %d, głośność %d%%%s; mikrofon: %s, poziom %d%%%s", dz.karta, dz.wyjscie,
           dz.glosnosc, dz.wyciszone ? ", wyciszone" : "", dz.mik.zrodlo ? c1_dzw_zrodlo_nazwa(dz.mik.zrodlo) : "brak",
           dz.mik.poziom, dz.mik.wyciszony ? ", wyciszony" : "");
}
