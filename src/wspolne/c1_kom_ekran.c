/* C1 — checking messages of ekran and its clients: windows, input, settings (ADR 0008; the split: c1_kom_wew.h). */
#include "c1_kom_wew.h"

#include "c1_czas.h"
#include "c1_dzwiek.h"
#include "c1_jezyk.h"
#include "c1_opis.h"
#include "c1_schowek.h"
#include "c1_skala_auto.h"
#include "c1_uslugi.h"

static int powierzchnia(uint32_t obiekt)
{
    return obiekt >= 1 && obiekt <= C1_POW_MAKS;
}

/* 0.10.11 step 2 (ADR 0051): a zone's VMM → ekran — a buffer of the card for its window, and "show it" with the damage;
 * 0.11.0 step 1: its guest asks for full screen / left it */
static int od_strefy(const struct c1_komunikat *k)
{
    if (k->typ == C1_KOM_PELNY_EKRAN)
        return powierzchnia(k->obiekt) && w(k->a, 0, 1) && zera(k, 1);
    if (k->typ == C1_KOM_OKNO_ZMIANA) /* 0.30.0 */
        return powierzchnia(k->obiekt) && zera(k, 0);
    if (!powierzchnia(k->obiekt) || !w(k->a, 1, C1_STREFA_BUFORY))
        return 0;
    if (k->typ == C1_KOM_STREFA_OBRAZ)
        return w(k->b, 0, C1_POW_MAKS_BOK) && w(k->c, 0, C1_POW_MAKS_BOK) && w(k->d, 0, C1_POW_MAKS_BOK) &&
               w(k->e, 0, C1_POW_MAKS_BOK);
    return w(k->b, 1, C1_POW_MAKS_BOK) && w(k->c, 1, C1_POW_MAKS_BOK) && w(k->d, 4, C1_STREFA_KROK_MAKS) && k->d % 4 == 0 &&
           (int64_t)k->d >= 4 * (int64_t)k->b && w(k->e, 0, C1_STREFA_PRZES_MAKS) && k->e % 4 == 0;
}

/* A set of zones that take files (bit nr - 1). */
static int strefy_plikow(int32_t zbior)
{
    for (int nr = 1; nr <= C1_STREFY_MAKS; nr++)
        if (!c1_strefa_z_plikami(nr) && (zbior >> (nr - 1) & 1))
            return 0;
    return w(zbior, 0, (int32_t)((1u << C1_STREFY_MAKS) - 1));
}

int c1_ustawienie_poprawne(int32_t klucz, int32_t wartosc)
{
    switch (klucz) {
    case C1_UST_MOTYW:
    case C1_UST_SEKUNDY:
        return w(wartosc, 0, 1);
    case C1_UST_MYSZ:
        return w(wartosc, 1, 3);
    case C1_UST_TAPETA:
        return w(wartosc, 0, C1_TAPETY - 1) || wartosc == C1_TAPETA_ZDJECIE;
    case C1_UST_ZDJECIE:
    case C1_UST_OPIS:
        return w(wartosc, 0, 1);
    case C1_UST_ROZDZIELCZOSC:
        return w(wartosc, 1, C1_TRYBY_MAKS);
    case C1_UST_SKALA: /* 0.21.0 (ADR 0089): 0 automatic */
        return wartosc == 0 || c1_skala_jest(wartosc);
    case C1_UST_SKALA_EKRANU:
        return c1_skala_jest(wartosc);
    case C1_UST_SKALA_AUTO: /* 0.21.0 step 8: a step of C1_SKALE, never below 100 % (c1_skala_auto) */
        return c1_skala_jest(wartosc) && wartosc >= 100;
    case C1_UST_JASNOSC: /* 0.23.0: 0 = no backlight */
        return wartosc == 0 || w(wartosc, C1_JASNOSC_MIN, 100);
    case C1_UST_ODSWIEZANIE: /* 0.25.12: 0 = the largest */
        return wartosc == 0 || w(wartosc, C1_ODSW_MIN, C1_HZ_MAKS);
    case C1_UST_JEZYK: /* 0.28.0 */
        return w(wartosc, 0, C1_JEZYK_MAKS);
    case C1_UST_PROGRAMY: /* 0.28.5 */
        return strefy_plikow(wartosc);
    case C1_UST_GLADZIK: /* 0.30.0 */
        return w(wartosc, 0, C1_GLADZIK_MASKA) && (wartosc & C1_GLADZIK_PREDKOSC) != 0;
    case C1_UST_POWIADOMIENIA: /* 0.32.0 */
        return w(wartosc, 0, C1_POWIAD_MASKA);
    case C1_UST_POWIAD_STREFY:
        return (wartosc & ~C1_STREFY_Z_POWIADOMIENIAMI) == 0;
    case C1_UST_STREFA_CZASU: /* 0.32.12 */
        return c1_strefa_czasu_jest(wartosc);
    default: /* the default program of a file type: one that opens it */
        return w(klucz, C1_UST_OTWIERANIE, C1_UST_OPIS - 1) && c1_dok_otwiera(wartosc, klucz - C1_UST_OTWIERANIE + 1);
    }
}

/* 0.11.0 step 4: what is dragged (PRZECIAGANIE, UPUSZCZANIE_CO: a..e) */
static int przeciagane(const struct c1_komunikat *k)
{
    return powierzchnia(k->obiekt) && w(k->a, 1, C1_PZ_MAKS) && w(k->b, 1, C1_DOK_MAKS) && w(k->c, 0, k->b) &&
           (k->d == 0 || wpis((uint32_t)k->d)) && w(k->e, 0, C1_DOK_ID_MAKS);
}

/* 0.12.0: sound on the screen — the pill of the volume (step 2; without a card, c = BRAK, a and b are 0), the speaker
 * on a session's bar (step 3: from the shell) and its click (to the shell) */
static int dzwiek(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    if (k->obiekt != 0)
        return 0;
    if (k->typ == C1_KOM_STREFA_WYCISZ) /* b: 0 its speaker, 1 its microphone (0.13.5 step 2) */
        return kier == C1_KIER_OD_EKRANU && w(k->a, 1, C1_STREFY_MAKS) && w(k->b, 0, 1) && zera(k, 2);
    if (kier != C1_KIER_DO_EKRANU)
        return 0;
    if (k->typ == C1_KOM_STREFA_DZWIEK) /* d, e: it hears the microphone, its microphone muted (0.13.5 step 2) */
        return w(k->a, 1, C1_STREFY_MAKS) && w(k->b, 0, 1) && w(k->c, 0, 1) && w(k->d, 0, 1) && w(k->e, 0, 1);
    return w(k->a, 0, C1_DZW_GLOSNOSC_MAKS) && w(k->b, 0, 1) && w(k->c, C1_DZW_WYJSCIE_BRAK, C1_DZW_WYJSCIE_GRA_MAKS) &&
           (k->c != C1_DZW_WYJSCIE_BRAK || (k->a == 0 && k->b == 0)) && zera(k, 3);
}

/* 0.28.5 (ADR 0104): the button "Pliki" on a zone window's bar */
static int pliki_strefy(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    if (k->obiekt != 0 || !w(k->a, 1, C1_STREFY_MAKS))
        return 0;
    switch (k->typ) {
    case C1_KOM_STREFA_PLIKI_KLIK:
        return kier == C1_KIER_OD_EKRANU && w(k->b, -C1_POZ_MAKS, C1_POZ_MAKS) && w(k->c, -C1_POZ_MAKS, C1_POZ_MAKS) &&
               zera(k, 3);
    case C1_KOM_STREFA_PLIKI_STAN:
        return kier == C1_KIER_DO_EKRANU && w(k->b, 0, C1_PS_CZEKA + C1_PS_ZOSTAWIONYCH) && w(k->c, 0, 1) &&
               w(k->d, 0, 1) && k->e == 0;
    case C1_KOM_STREFA_GEST:
        return kier == C1_KIER_OD_EKRANU ? w(k->b, -1, C1_GEST_MAKS_S) && w(k->c, 0, 1) && zera(k, 3)
                                         : kier == C1_KIER_DO_EKRANU && zera(k, 1);
    default: /* STREFA_UPUSC */
        return kier == C1_KIER_DO_EKRANU && zera(k, 1);
    }
}

/* POWIERZCHNIA: a window, the desktop or a panel */
static int nowa_powierzchnia(const struct c1_komunikat *k)
{
    if (!powierzchnia(k->obiekt) || !w(k->a, 1, C1_POW_MAKS_BOK) || !w(k->b, 1, C1_POW_MAKS_BOK))
        return 0;
    if (k->c == C1_POW_OKNO) /* e: 1 replaces the window surface obiekt (0.10.5 step 4) */
        return w(k->e, 0, 1) && w(k->d, 0, k->e == 0 ? C1_POW_SRODEK : 0);
    if (k->c == C1_POW_PULPIT)
        return k->d == 0 && k->e == 0;
    return (k->c == C1_POW_PANEL || k->c == C1_POW_ZABEZPIECZENIA) && w(k->d, C1_POZ_MIN, C1_POZ_MAKS) &&
           w(k->e, C1_POZ_MIN, C1_POZ_MAKS);
}

/* 0.11.0 steps 4, 5 (ADR 0052, T6, T8): between windows — dragging, the clipboard */
static int miedzy_oknami(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_SCHOWEK_USTAW:
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 1, (int32_t)C1_SCHOWEK_MAKS) && zera(k, 1);
    case C1_KOM_SCHOWEK_DAJ:
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && zera(k, 0);
    case C1_KOM_SCHOWEK:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, 1, (int32_t)C1_SCHOWEK_MAKS) &&
               w(k->b, 0, C1_STREFY_MAKS) && zera(k, 2);
    case C1_KOM_PRZECIAGANIE:
        return kier == C1_KIER_DO_EKRANU && przeciagane(k);
    case C1_KOM_PRZECIAGANIE_APL:
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, (1 << C1_APL_MAKS) - 1) && zera(k, 1);
    case C1_KOM_UPUSZCZANIE_CO:
        return kier == C1_KIER_OD_EKRANU && przeciagane(k);
    case C1_KOM_PRZECIAGANIE_CEL:
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) &&
               ((k->a == 0 && k->b == 0) || (k->a == C1_PC_FOLDER && w(k->b, 1, C1_DOK_ID_MAKS)) ||
                (k->a == C1_PC_KOSZ && k->b == 0)) && zera(k, 2);
    case C1_KOM_UPUSZCZANIE:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, -C1_POZ_MAKS, C1_POZ_MAKS) &&
               w(k->b, -C1_POZ_MAKS, C1_POZ_MAKS) && w(k->c, C1_UP_RUCH, C1_UP_UPUSC) && w(k->d, 0, C1_MOD_MASKA) && k->e == 0;
    case C1_KOM_PRZECIAGANIE_GDZIE:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, 1) && zera(k, 1);
    case C1_KOM_PRZECIAGANIE_KONIEC:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) &&
               ((k->a == C1_PC_FOLDER && w(k->b, 1, C1_DOK_ID_MAKS)) || (k->a == C1_PC_KOSZ && k->b == 0) ||
                (k->a == C1_PC_STREFA && w(k->b, 1, C1_STREFY_MAKS)) || (k->a == C1_PC_APLIKACJA && w(k->b, 1, C1_APL_MAKS))) && w(k->c, 0, C1_MOD_MASKA) && zera(k, 3);
    case C1_KOM_UPUSC_STREFA:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, (int32_t)C1_PS_POZ_MAKS) &&
               w(k->b, 0, (int32_t)C1_PS_POZ_MAKS) && w(k->c, 1, C1_PRZ_DO_STREFY_MAKS) && zera(k, 3);
    default:
        return 0;
    }
}

/* USTAW: what ekran says of itself (a photo kept, a test client, the scale in force and the automatic one, no
 * backlight) nobody sets. */
static int ustaw(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    return kier == C1_KIER_DO_EKRANU && k->obiekt == 0 && k->a != C1_UST_ZDJECIE && k->a != C1_UST_OPIS &&
           k->a != C1_UST_SKALA_EKRANU && k->a != C1_UST_SKALA_AUTO && (k->a != C1_UST_JASNOSC || k->b != 0) &&
           c1_ustawienie_poprawne(k->a, k->b) && zera(k, 2);
}

/* What ekran tells of itself: a setting, a mode of the card, a refresh rate of the mode in force. */
static int o_ekranie(const struct c1_komunikat *k)
{
    switch (k->typ) {
    case C1_KOM_USTAWIENIE:
        return k->obiekt == 0 && c1_ustawienie_poprawne(k->a, k->b) && zera(k, 2);
    case C1_KOM_TRYB:
        return k->obiekt >= 1 && k->obiekt <= C1_TRYBY_MAKS && w(k->a, C1_TRYB_MIN_SZER, C1_POW_MAKS_BOK) &&
               w(k->b, C1_TRYB_MIN_WYS, C1_POW_MAKS_BOK) && w(k->c, 0, 1000) && w(k->d, 0, 1) && k->e == 0;
    case C1_KOM_ODSWIEZANIE:
        return w(k->b, 1, C1_ODSW_MAKS) && k->obiekt >= 1 && k->obiekt <= (uint32_t)k->b &&
               w(k->a, C1_ODSW_MIN, C1_HZ_MAKS) && zera(k, 2);
    default:
        return 0;
    }
}

/* 0.30.0 (ADR 0115): the fingers on a touchpad — a pinch over a window, three fingers for the shell */
static int gladzik(const struct c1_komunikat *k)
{
    if (k->typ == C1_KOM_GEST)
        return k->obiekt == 0 && w(k->a, C1_GEST_GORA, C1_GEST_PRAWO) && zera(k, 1);
    return powierzchnia(k->obiekt) && w(k->a, -C1_POZ_MAKS, C1_POZ_MAKS) && w(k->b, -C1_POZ_MAKS, C1_POZ_MAKS) &&
           w(k->c, C1_SZCZYP_START, C1_SZCZYP_KONIEC) && w(k->d, C1_SZCZYP_MIN, C1_SZCZYP_MAKS) &&
           (k->c != C1_SZCZYP_START || k->d == C1_SZCZYP_JEDEN) && k->e == 0;
}

/* a × b: the picture of a zone's window */
static int rozmiar_okna(const struct c1_komunikat *k)
{
    return w(k->a, C1_OKNO_MIN_SZER, C1_POW_MAKS_BOK) && w(k->b, C1_OKNO_MIN_WYS, C1_POW_MAKS_BOK);
}

/* Messages of ekran and its clients (ADR 0008); 0 also for a type of another group. */
int c1_kom_sprawdz_ekran(const struct c1_komunikat *k, enum c1_kanal_kierunek kier)
{
    switch (k->typ) {
    case C1_KOM_POWIERZCHNIA:
        return kier == C1_KIER_DO_EKRANU && nowa_powierzchnia(k);
    case C1_KOM_ZATWIERDZ:
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, 1) && w(k->b, 0, C1_POW_MAKS_BOK) &&
               w(k->c, 0, C1_POW_MAKS_BOK) && w(k->d, 0, C1_POW_MAKS_BOK) && w(k->e, 0, C1_POW_MAKS_BOK);
    case C1_KOM_POKAZ: case C1_KOM_KLAWISZE_PULPITU: /* 0.28.0 */
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, 1) && zera(k, 1);
    case C1_KOM_STREFA_BUFOR: case C1_KOM_STREFA_OBRAZ: case C1_KOM_PELNY_EKRAN: /* 0.10.11 step 2, 0.11.0 step 1 */
    case C1_KOM_OKNO_ZMIANA:
        return kier == C1_KIER_DO_EKRANU && od_strefy(k);
    case C1_KOM_PRZESUN:
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, C1_POZ_MIN, C1_POZ_MAKS) &&
               w(k->b, C1_POZ_MIN, C1_POZ_MAKS) && zera(k, 2);
    case C1_KOM_PRZECIAGNIJ: case C1_KOM_MINIMALIZUJ: case C1_KOM_USUN:
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && zera(k, 0);
    case C1_KOM_AKTYWUJ_OKNO: case C1_KOM_MINIMALIZUJ_OKNO: case C1_KOM_ZAMKNIJ_OKNO:
        return kier == C1_KIER_DO_EKRANU && k->obiekt != 0 && zera(k, 0);
    case C1_KOM_USTAW:
        return ustaw(k, kier);
    case C1_KOM_OPIS: /* 0.10.2 step 2 (ADR 0045) */
        return kier == C1_KIER_DO_EKRANU && powierzchnia(k->obiekt) && w(k->a, 0, C1_OPIS_MAKS) && zera(k, 1);
    case C1_KOM_OPIS_PYTANIE:
        return kier == C1_KIER_DO_EKRANU && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_GLOSNOSC_POKAZ: case C1_KOM_STREFA_DZWIEK: case C1_KOM_STREFA_WYCISZ: /* 0.12.0 steps 2, 3 */
        return dzwiek(k, kier);
    case C1_KOM_STREFA_PLIKI_KLIK: case C1_KOM_STREFA_PLIKI_STAN: case C1_KOM_STREFA_GEST: case C1_KOM_STREFA_UPUSC:
        return pliki_strefy(k, kier);
    case C1_KOM_OPIS_EKRANU:
        return kier == C1_KIER_OD_EKRANU && k->obiekt == 0 && w(k->a, 0, C1_OPIS_EKRAN_MAKS) &&
               w(k->b, 1, C1_POW_MAKS_BOK) && w(k->c, 1, C1_POW_MAKS_BOK) && zera(k, 3);
    case C1_KOM_TAPETA_ZDJECIE:
        return kier == C1_KIER_DO_EKRANU && k->obiekt == 0 && w(k->a, 1, C1_DEK_MAKS_W) && w(k->b, 1, C1_DEK_MAKS_H) &&
               zera(k, 2);
    case C1_KOM_PRZECIAGANIE: case C1_KOM_UPUSZCZANIE_CO: case C1_KOM_PRZECIAGANIE_CEL: case C1_KOM_UPUSZCZANIE:
    case C1_KOM_PRZECIAGANIE_APL: case C1_KOM_PRZECIAGANIE_GDZIE: case C1_KOM_PRZECIAGANIE_KONIEC: case C1_KOM_UPUSC_STREFA:
    case C1_KOM_SCHOWEK_USTAW: case C1_KOM_SCHOWEK_DAJ: case C1_KOM_SCHOWEK:
        return miedzy_oknami(k, kier);
    case C1_KOM_WITAJ:
        return kier == C1_KIER_OD_EKRANU && k->obiekt == 0 && w(k->a, 1, C1_POZ_MAKS) && w(k->b, 1, C1_POZ_MAKS) &&
               w(k->c, 1, C1_ROLA_MAKS) && w(k->d, 0, C1_KLIENT_NR_MAKS) && w(k->e, 0, C1_HZ_MAKS);
    case C1_KOM_WSKAZNIK:
        return kier == C1_KIER_OD_EKRANU && k->obiekt <= C1_POW_MAKS && w(k->a, -C1_POZ_MAKS, C1_POZ_MAKS) &&
               w(k->b, -C1_POZ_MAKS, C1_POZ_MAKS) && w(k->c, C1_WSK_RUCH, C1_WSK_WYJSCIE) &&
               w(k->d, C1_PRZYCISK_BRAK, C1_PRZYCISK_SRODKOWY) && w(k->e, 0, C1_MOD_MASKA);
    case C1_KOM_PRZEWIN:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, -C1_POZ_MAKS, C1_POZ_MAKS) &&
               w(k->b, -C1_POZ_MAKS, C1_POZ_MAKS) && w(k->c, -C1_PRZEWIN_MAKS, C1_PRZEWIN_MAKS) &&
               w(k->d, -C1_PRZEWIN_MAKS, C1_PRZEWIN_MAKS) && (k->c != 0 || k->d != 0) &&
               w(k->e, C1_PRZEWIN_KOLKO, C1_PRZEWIN_TOUCHPAD);
    case C1_KOM_KLAWISZ:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && w(k->a, 1, C1_KLAWISZ_MAKS) && w(k->b, 0, 2) &&
               w(k->c, 0, C1_MOD_MASKA) && zera(k, 3);
    case C1_KOM_FOKUS: case C1_KOM_WIDOCZNOSC:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) &&
               w(k->a, 0, k->typ == C1_KOM_FOKUS ? 1 : C1_ZASLONIETE) && zera(k, 1);
    case C1_KOM_ROZMIAR:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && rozmiar_okna(k) &&
               w(k->c, C1_ROZMIAR_ZWYKLY, C1_ROZMIAR_PELNY) && zera(k, 3);
    case C1_KOM_OKNO_SESJI: /* 0.30.0: a size, or none */
        return kier == C1_KIER_OD_EKRANU && k->obiekt == 0 && (rozmiar_okna(k) || (k->a == 0 && k->b == 0)) && zera(k, 2);
    case C1_KOM_SZCZYPANIE: case C1_KOM_GEST: /* 0.30.0 */
        return kier == C1_KIER_OD_EKRANU && gladzik(k);
    case C1_KOM_ZNAKI: /* 0.31.0 (ADR 0123) */
        return (kier == C1_KIER_STEROWANIE || kier == C1_KIER_OD_EKRANU) && k->obiekt == 0 && zera(k, 0);
    case C1_KOM_RAMKA: case C1_KOM_ZAMKNIJ:
        return kier == C1_KIER_OD_EKRANU && powierzchnia(k->obiekt) && zera(k, 0);
    case C1_KOM_OKNO:
        return kier == C1_KIER_OD_EKRANU && k->obiekt != 0 && w(k->b, 1, C1_OKNO_STAN_MAKS) &&
               ((w(k->a, 1, C1_APL_MAKS) && k->c == 0) || (k->a == 0 && w(k->c, 1, C1_STREFY_MAKS))) && zera(k, 3);
    case C1_KOM_USTAWIENIE: case C1_KOM_TRYB: case C1_KOM_ODSWIEZANIE:
        return kier == C1_KIER_OD_EKRANU && o_ekranie(k);
    default:
        return 0;
    }
}
