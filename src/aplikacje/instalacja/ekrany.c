/* C1 Instalator (window) — what each screen shows: the list of disks (or what to do without a C1 stick),
 * the confirmation, the progress, the result, Secure Boot; for a disk with C1 the card "the update is in Ustawienia"
 * (0.10.5 step 1, D3). */
#include <stdio.h>
#include <string.h>

#include "c1_inst_teksty.h"
#include "c1_jezyk.h"
#include "c1_manifest.h"
#include "c1_opis_klient.h"
#include "instalacja.h"

/* "Dysk NVMe · 512 GB" (0.14.8 step 1: the sizes of the map's legend — "1 TB", not "1000 GB"). */
void opis_dysku(int i, char *buf, size_t n)
{
    static const char *const rodzaje[] = { "", TS("Dysk SATA"), TS("Dysk NVMe"), TS("Dysk wirtualny"), TS("Dysk") };
    char r[24];
    mapa_rozmiar(dyski[i].mib, r, sizeof r);
    snprintf(buf, n, "%s · %s", c1_t(rodzaje[dyski[i].rodzaj]), r);
}

static void rysuj_naglowek_listy(struct c1_obraz *o, const struct c1_motyw *m)
{
    if (zainstalowany()) { /* 0.7.2: C1 already runs from this computer's disk — not "install" */
        c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, T("Clan C1 jest zainstalowany"), c1_kolor(m->tekst, 255), 0);
        c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 50, T("System i Twoje zaszyfrowane dane są na dysku tego komputera."),
                 c1_kolor(m->tekst2, 255), 0);
    } else {
        c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, T("Zainstaluj Clan C1"), c1_kolor(m->tekst, 255), 0);
        /* 0.14.8 step 2 (ADR 0076): beside another system — in its free space */
        c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 50, T("Wybierz dysk. Na dysku z innym systemem C1 może zająć samo wolne miejsce,"),
                 c1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO);
        c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 68, T("a tamten system zostanie nietknięty (najmniej 16 GB wolnego miejsca)."),
                 c1_kolor(m->tekst3, 255), 0);
    }
}

/* Nothing to copy: no button, only what to do (each list ends with NULL). */
static void rysuj_bez_zrodla(struct c1_obraz *o, const struct c1_motyw *m)
{
    int i;
    static const char *const kroki_iso[] = {
        TS("C1 działa teraz z obrazu .iso. W nim nie ma kopii systemu do instalacji."),
        TS("1. Pobierz plik c1-…-usb.img.xz (Releases, obok .iso)."),
        TS("2. Nagraj go na pendrive (Rufus albo balenaEtcher)."),
        TS("3. Uruchom komputer z tego pendrive'a (F12) i otwórz Instalator."),
        NULL,
    };
    static const char *const kroki_dwa[] = {
        TS("Podłączone są dwa pendrive'y z Clan C1. Nie wiadomo, który skopiować."),
        TS("Odłącz ten, z którego komputer nie startował, i otwórz Instalator jeszcze raz."),
        NULL,
    };
    const char *const *t = zrodlo == 2 ? kroki_dwa : kroki_iso;
    if (zrodlo != 2 && zainstalowany()) { /* C1 runs from this disk: the card about Ustawienia (karta) */
        c1_tekst(o, C1_CZ_TEKST, LEWO, DYSKI_Y + KARTA_H + 32,
                 T("Instalacja od nowa: podłącz pendrive z Clan C1 i otwórz Instalator jeszcze raz."),
                 c1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO);
        return;
    }
    for (i = 0; t[i]; i++)
        c1_tekst(o, i == 0 ? C1_CZ_TEKST_MOCNA : C1_CZ_TEKST, LEWO, DYSKI_Y + 20 + i * 26 + (i > 0 ? 8 : 0), c1_t(t[i]),
                 c1_kolor(i == 0 ? m->tekst : m->tekst2, 255), apl.szer - 2 * LEWO);
}

/* The second line of a card: C1 on it, or — without a bar — what kind of disk it is (0.14.8 step 1). */
static const char *druga_linia(int i, char *buf, size_t n)
{
    if (dyski[i].c1) {
        char w[16] = "", z[40] = "";
        if (wersja_dysku(i) > 0)
            c1_wersja_tekst((uint32_t)wersja_dysku(i), w, sizeof w);
        if (dyski[i].ab_slot && dyski[i].ab_zapas > 0) {
            char t[16];
            c1_wersja_tekst((uint32_t)dyski[i].ab_zapas, t, sizeof t);
            snprintf(z, sizeof z, T(" (zapasowa: %s)"), t);
        }
        snprintf(buf, n, T("Jest na nim Clan C1%s%s%s%s"), w[0] ? " " : "", w, z,
                 dyski[i].zajety ? T(" z Twoimi danymi (używany teraz)") : "");
        return buf;
    }
    if (mapa_legenda(i, NULL) > 0)
        return NULL; /* the bar and the legend say it */
    switch (dyski[i].mapa) {
    case C1_MAPA_PUSTY:
        return T("Pusty dysk");
    case C1_MAPA_MBR:
        return T("Tablica partycji w starym formacie (MBR). Wszystko na nim zostanie usunięte");
    case C1_MAPA_USZKODZONA:
        return T("Tablica partycji jest uszkodzona. Wszystko na nim zostanie usunięte");
    default:
        return T("Wszystko, co jest na tym dysku, zostanie usunięte");
    }
}

static void rysuj_dyski(struct c1_obraz *o, const struct c1_motyw *m)
{
    char buf[200];
    const char *t;
    int32_t y, h;
    int i, r;
    for (i = 0; i < n_dyskow; i++) {
        y = dysk_y(i) - DYSKI_Y; /* in the part that scrolls */
        h = dysk_h(i);
        if (i == wybrany)
            c1_zaokraglony(o, LEWO, (float)y, (float)(apl.szer - 2 * LEWO), (float)h, 10, c1_kolor(m->zaznaczenie, 255));
        else if (i == hover)
            c1_zaokraglony(o, LEWO, (float)y, (float)(apl.szer - 2 * LEWO), (float)h, 10, c1_kolor(m->najechanie, 255));
        c1_obrys(o, LEWO, (float)y, (float)(apl.szer - 2 * LEWO), (float)h, 10, i == wybrany ? 1.5f : 1.0f,
                 c1_kolor(i == wybrany ? m->akcent : m->tekst, i == wybrany ? 255 : 36));
        /* c1: opis ekranu */
        snprintf(buf, sizeof buf, "dysk %d", i + 1);
        c1_el(C1_EL_WIERSZ, buf, LEWO, y, apl.szer - 2 * LEWO, h, i == wybrany);
        c1_ikona(o, C1_IK_DYSK, LEWO + 16, (float)y + 18, 24, c1_kolor(m->tekst, 255));
        opis_dysku(i, buf, sizeof buf);
        c1_tekst(o, C1_CZ_TEKST_MOCNA, LEWO + 56, y + 26, buf, c1_kolor(m->tekst, 255), 0);
        if ((t = druga_linia(i, buf, sizeof buf)) != NULL)
            c1_tekst(o, C1_CZ_MALA, LEWO + 56, y + 45, t, c1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO - 72);
        mapa_rysuj(o, m, i, y);
        r = ocena_dysku(i, buf, sizeof buf);
        if (buf[0]) /* 0.28.0 (ADR 0102): what C1 can do here */
            c1_tekst(o, C1_CZ_MALA_MOCNA, LEWO + 56, y + h - 16, buf,
                     c1_kolor(r == OCENA_OBOK || r == OCENA_PARTYCJA ? m->tekst : m->akcent_tekst, 255), apl.szer - 2 * LEWO - 72);
    }
}

/* No disk to install on (0.28.0: and why, when a controller in RAID mode may hide it). */
static void rysuj_brak_dysku(struct c1_obraz *o, const struct c1_motyw *m)
{
    static const char *const raid_t[] = {
        TS("Kontroler dysków działa w trybie RAID (Intel RST albo VMD) i ukrywa dysk przed C1."),
        TS("W ustawieniach komputera (BIOS) przełącz go na AHCI i uruchom C1 jeszcze raz."),
        TS("Jest tam Windows? Najpierw przygotuj go do zmiany, bo może się nie uruchomić."),
    };
    c1_tekst(o, C1_CZ_TEKST, LEWO, DYSKI_Y + 20, T("Nie znaleziono dysku wewnętrznego."), c1_kolor(m->tekst, 255), 0);
    for (int i = 0; raid && i < 3; i++)
        c1_tekst(o, C1_CZ_MALA, LEWO, DYSKI_Y + 50 + i * 20, c1_t(raid_t[i]), c1_kolor(i == 2 ? m->akcent_tekst : m->tekst2, 255),
                 apl.szer - 2 * LEWO);
}

/* 0.10.5 step 1 (D3, sketch 4): the update of C1 on a disk is in Ustawienia → Aktualizacje — a card with the link. */
static void karta(struct c1_obraz *o, const struct c1_motyw *m)
{
    int32_t y = karta_y();
    if (y == KARTY_NIE_MA)
        return;
    if (zrodlo == 1)
        y -= DYSKI_Y; /* under the disks, in the part that scrolls */
    c1_zaokraglony(o, LEWO, (float)y, (float)(apl.szer - 2 * LEWO), KARTA_H, 10, c1_kolor(m->pole, 255));
    c1_ikona(o, C1_IK_AKTUALIZACJE, LEWO + 16, (float)y + 16, 20, c1_kolor(m->akcent_tekst, 255));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, LEWO + 48, y + 31, T("Aktualizacja jest teraz w Ustawieniach."), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_MALA, LEWO + 48, y + 52, T("Tam zaktualizujesz C1 na dysku z pendrive'a z nowszą wersją."),
             c1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO - 64);
    c1_tekst(o, C1_CZ_MALA_MOCNA, LEWO + 48, y + 74, AKT_LINK, c1_kolor(hover == 13 ? m->akcent : m->akcent_tekst, 255), 0);
    c1_el(C1_EL_PRZYCISK, AKT_LINK, LEWO + 48, y + 56, c1_tekst_szer(C1_CZ_MALA_MOCNA, AKT_LINK), 28, 0);
}

static void rysuj_liste(struct c1_obraz *o, const struct c1_motyw *m)
{
    rysuj_naglowek_listy(o, m);
    if (zrodlo != 1) {
        rysuj_bez_zrodla(o, m);
        karta(o, m);
    } else if (n_dyskow == 0) {
        rysuj_brak_dysku(o, m);
    } else {
        struct c1_obraz l = c1_przewijane_poczatek(o, lista());
        rysuj_dyski(&l, m);
        karta(&l, m);
        c1_przewijane_koniec(o, m, lista());
    }
    /* Also without a system to copy — C1 started from the disk it was installed on is where Secure Boot is turned
     * on, and that C1 lists no disk to install to */
    if (sb >= 0)
        c1_tekst(o, C1_CZ_TEKST, LEWO, przyciski_y() + 23, SB_LINK, c1_kolor(hover == 12 ? m->akcent : m->akcent_tekst, 255),
                 0);
}

/* C1 anew in its own place, or C1 away (0.14.8 step 2): only C1 goes — the others stay. The y below it. */
static int32_t potwierdz_c1(struct c1_obraz *o, const struct c1_motyw *m, const char *d)
{
    char buf[300], s[24];
    int32_t od = 0, mib = 0, w = apl.szer - 2 * LEWO;
    miejsce_dysku(wybrany, &od, &mib);
    mapa_rozmiar(mib, s, sizeof s);
    c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, cel == CEL_USUN ? T("Usunąć C1 z tego dysku?") : T("Na pewno?"), c1_kolor(m->tekst, 255), 0);
    if (cel == CEL_USUN)
        snprintf(buf, sizeof buf, T("Partycje C1 znikną, a ich miejsce (%s) wróci jako wolne."), s);
    else
        snprintf(buf, sizeof buf, T("C1 zostanie zainstalowany od nowa w swoim miejscu (%s)."), s);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 58, d, c1_kolor(m->tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 84, buf, c1_kolor(m->tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 108, T("Windows i inne partycje zostają nietknięte."), c1_kolor(m->tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 140, T("Twoje pliki w C1, hasło i sesje przeglądarki znikną."),
             c1_kolor(m->akcent_tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 164, T("Tego nie da się cofnąć."), c1_kolor(m->akcent_tekst, 255), w);
    return GORA + 204;
}

/* 0.16.0 (ADR 0081): C1 in a partition made for it — that partition goes, the others stay. The y below it. */
static int32_t potwierdz_partycje(struct c1_obraz *o, const struct c1_motyw *m, const char *d)
{
    const struct dysk *dy = &dyski[wybrany];
    char buf[200], s[24];
    int32_t w = apl.szer - 2 * LEWO;
    int obok = partycja >= 0 && ((partycja > 0 && dy->czesci[partycja - 1].rodzaj == C1_CZ_WOLNE) ||
                                 (partycja + 1 < dy->n_czesci && dy->czesci[partycja + 1].rodzaj == C1_CZ_WOLNE));
    mapa_rozmiar(partycja >= 0 ? dy->czesci[partycja].mib : 0, s, sizeof s);
    c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, T("Na pewno?"), c1_kolor(m->tekst, 255), 0);
    snprintf(buf, sizeof buf, T("C1 zajmie partycję %s%s."), s, obok ? T(" i wolne miejsce obok niej") : "");
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 58, d, c1_kolor(m->tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 84, buf, c1_kolor(m->tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 108, T("Windows i inne partycje zostają nietknięte."), c1_kolor(m->tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 140, T("Wszystkie pliki z tej partycji znikną."), c1_kolor(m->akcent_tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 164, T("Tego nie da się cofnąć. Ważne pliki skopiuj najpierw gdzie indziej."),
             c1_kolor(m->akcent_tekst, 255), w);
    return GORA + 204;
}

/* 0.14.8 step 1 (D2): what disappears — the map's groups (Windows with BitLocker…), else the words as before. */
static void rysuj_potwierdz(struct c1_obraz *o, const struct c1_motyw *m)
{
    char buf[200], d[120];
    int32_t y;
    opis_dysku(wybrany, d, sizeof d);
    if (cel == CEL_USUN || cel == CEL_W_MIEJSCU_C1) {
        y = potwierdz_c1(o, m, d);
    } else if (cel == CEL_W_PARTYCJI) {
        y = potwierdz_partycje(o, m, d);
    } else if (mapa_legenda(wybrany, NULL) > 0 && (!dyski[wybrany].zajety || inne_systemy(wybrany))) {
        c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, T("Na pewno?"), c1_kolor(m->tekst, 255), 0);
        snprintf(buf, sizeof buf, T("%s. Zniknie wszystko, co na nim jest:"), d);
        c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 58, buf, c1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
        y = mapa_co_zniknie(o, m, wybrany, GORA + 78) + 8;
        c1_tekst(o, C1_CZ_TEKST, LEWO, y, T("Tego nie da się cofnąć. Ważne pliki skopiuj najpierw na inny nośnik."),
                 c1_kolor(m->akcent_tekst, 255), apl.szer - 2 * LEWO);
        y += 36;
    } else { /* 0.10.10 step 1: C1 with the data in use on it — they go too */
        c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, T("Na pewno?"), c1_kolor(m->tekst, 255), 0);
        c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 58, d, c1_kolor(m->tekst, 255), 0);
        c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 84,
                 dyski[wybrany].zajety ? T("Wszystko na tym dysku zostanie usunięte: Clan C1, Twoje pliki,")
                                       : T("Wszystko na tym dysku zostanie usunięte: pliki, inne systemy,"),
                 c1_kolor(m->akcent_tekst, 255), 0);
        c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 104,
                 dyski[wybrany].zajety ? T("hasło i sesje przeglądarki. Tego nie da się cofnąć.") : T("partycje. Tego nie da się cofnąć."),
                 c1_kolor(m->akcent_tekst, 255), 0);
        y = GORA + 144;
    }
    c1_tekst(o, C1_CZ_MALA, LEWO, y, T("Wpisz USUŃ, aby potwierdzić"), c1_kolor(m->tekst2, 255), 0);
    y += 8;
    c1_zaokraglony(o, LEWO, (float)y, POLE_W, POLE_H, 8, c1_kolor(m->pole, 255));
    c1_obrys(o, LEWO, (float)y, POLE_W, POLE_H, 8, 1.5f, c1_kolor(m->akcent, 255));
    c1_el(C1_EL_POLE, "Wpisz USUŃ", LEWO, y, POLE_W, POLE_H, 0);
    memcpy(buf, pole, pole_dl);
    buf[pole_dl] = '\0';
    c1_tekst(o, C1_CZ_TEKST, LEWO + 14, y + 25, buf, c1_kolor(m->tekst, 255), POLE_W - 28);
    c1_prostokat(o, LEWO + 14 + c1_tekst_szer(C1_CZ_TEKST, buf), y + 10, 2, 19, c1_kolor(m->akcent, 255));
}

static void rysuj_postep(struct c1_obraz *o, const struct c1_motyw *m)
{
    char buf[32];
    int32_t w = apl.szer - 2 * LEWO;
    c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, cel == CEL_USUN ? T("Usuwam C1") : T("Instaluję"), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 90, c1_inst_etap_tekst(etap), c1_kolor(m->tekst2, 255), 0);
    snprintf(buf, sizeof buf, "%d%%", procent);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, apl.szer - LEWO - c1_tekst_szer(C1_CZ_TEKST_MOCNA, buf), GORA + 90, buf,
             c1_kolor(m->tekst, 255), 0);
    c1_zaokraglony(o, LEWO, GORA + 104, (float)w, 8, 4, c1_kolor(m->tekst, 24));
    if (procent > 0)
        c1_zaokraglony(o, LEWO, GORA + 104, (float)(w * procent / 100 < 8 ? 8 : w * procent / 100), 8, 4,
                       c1_kolor(m->akcent, 255));
    c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 140, T("Nie wyłączaj komputera ani nie wyjmuj pendrive'a."),
             c1_kolor(m->tekst3, 255), 0);
}

static void rysuj_gotowe(struct c1_obraz *o, const struct c1_motyw *m)
{
    const char *start;
    c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, T("Gotowe"), c1_kolor(m->tekst, 255), 0);
    if (cel == CEL_USUN) { /* 0.14.8 step 2: C1 away — the room is free again */
        c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 64, T("Clan C1 został usunięty z dysku. Jego miejsce jest wolne."),
                 c1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
        c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 96,
                 T("W Windowsie dołączysz je do partycji: Zarządzanie dyskami → Rozszerz wolumin."),
                 c1_kolor(m->tekst3, 255), apl.szer - 2 * LEWO);
        return;
    }
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 64, T("Clan C1 jest na dysku tego komputera."), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 88, T("Wyłącz komputer, wyjmij pendrive i włącz go ponownie."), c1_kolor(m->tekst, 255), 0);
    /* 0.14.8 step 1 (ADR 0072): the boot entry "Clan C1" — or, when the firmware took none, its boot menu; step 2: beside
     * another system first only with the switch D1 */
    if (wpis != C1_WPIS_ZAPISANY)
        start = T("Wybierz C1 z menu startowego komputera (F12, Esc albo F8 przy starcie).");
    else if (cel == CEL_CALY || (cel == CEL_OBOK && domyslnie))
        start = T("Komputer uruchomi Clan C1 sam: C1 jest pierwszy na jego liście startu.");
    else
        start = T("Komputer uruchomi się jak dotąd. C1 wybierzesz z menu startowego (F12, Esc albo F8).");
    c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 120, start, c1_kolor(wpis == C1_WPIS_ZAPISANY ? m->tekst3 : m->akcent_tekst, 255),
             apl.szer - 2 * LEWO);
}

static void rysuj_sb(struct c1_obraz *o, const struct c1_motyw *m)
{
    char buf[200];
    int32_t y;
    int i;
    static const char *const kroki[] = {
        TS("1. Kliknij „Przygotuj klucz C1” i uruchom komputer ponownie (bez pendrive'a)."),
        TS("2. Pojawi się niebieski ekran MokManagera. W ciągu 10 sekund naciśnij dowolny klawisz."),
        TS("3. Wybierz Enroll MOK → Continue → Yes, wpisz hasło: clan → Reboot."),
        TS("4. Przy starcie F1 (BIOS) → Security → Secure Boot → Enabled, zapisz (F10)."),
    };
    const char *stan_sb = sb == C1_SB_WL ? T("włączony") : sb == C1_SB_WYL ? T("wyłączony") : T("nieznany (start bez UEFI)");
    const char *stan_k = sbk == C1_SBK_JEST    ? T("wpisany")
                         : sbk == C1_SBK_CZEKA ? T("czeka na potwierdzenie przy następnym starcie")
                                               : T("nie wpisany");
    c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, "Secure Boot", c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 50, T("Komputer uruchomi tylko system podpisany kluczem, który zna. Podmieniony"),
             c1_kolor(m->tekst2, 255), 0);
    c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 68, T("albo uszkodzony C1 się nie uruchomi."), c1_kolor(m->tekst2, 255), 0);
    snprintf(buf, sizeof buf, "Secure Boot: %s", stan_sb);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, LEWO, GORA + 104, buf, c1_kolor(m->tekst, 255), 0);
    snprintf(buf, sizeof buf, T("Klucz C1: %s"), stan_k);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, LEWO, GORA + 128, buf, c1_kolor(m->tekst, 255), 0);
    y = GORA + 164;
    if (!sb_prawdziwy) {
        c1_tekst(o, C1_CZ_TEKST, LEWO, y, T("To wersja deweloperska (bez klucza wydania). Jej klucza nie wpisujemy."),
                 c1_kolor(m->akcent_tekst, 255), apl.szer - 2 * LEWO);
        c1_tekst(o, C1_CZ_MALA, LEWO, y + 24, T("Dodaj sekret C1_KLUCZ_PODPISU (docs/INSTRUKCJA.md), potem"),
                 c1_kolor(m->tekst2, 255), 0);
        c1_tekst(o, C1_CZ_MALA, LEWO, y + 42, T("zainstaluj podpisaną wersję i wróć tutaj."), c1_kolor(m->tekst2, 255), 0);
    } else if (sbk == C1_SBK_JEST && sb == C1_SB_WL) {
        c1_tekst(o, C1_CZ_TEKST, LEWO, y, T("Wszystko gotowe: Secure Boot chroni ten komputer."), c1_kolor(m->tekst, 255), 0);
    } else if (sbk == C1_SBK_JEST) {
        c1_tekst(o, C1_CZ_TEKST, LEWO, y, T("Klucz jest wpisany. Zostało włączenie Secure Boot:"), c1_kolor(m->tekst, 255), 0);
        c1_tekst(o, C1_CZ_TEKST, LEWO, y + 24, c1_t(kroki[3]), c1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
    } else if (sb == C1_SB_NIEZNANY) {
        c1_tekst(o, C1_CZ_TEKST, LEWO, y, T("Ten start nie ma zmiennych UEFI. Uruchom C1 z dysku albo pendrive'a"),
                 c1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
        c1_tekst(o, C1_CZ_TEKST, LEWO, y + 22, T("w trybie UEFI."), c1_kolor(m->tekst, 255), 0);
    } else {
        for (i = 0; i < 4; i++)
            c1_tekst(o, C1_CZ_MALA, LEWO, y + i * 22, c1_t(kroki[i]),
                     c1_kolor(sbk == C1_SBK_CZEKA && i == 0 ? m->tekst3 : m->tekst, 255), apl.szer - 2 * LEWO);
        if (sb_wynik == C1_SBP_BLAD)
            c1_tekst(o, C1_CZ_MALA_MOCNA, LEWO, y + 96, T("Nie udało się zapisać klucza w pamięci UEFI."),
                     c1_kolor(m->akcent_tekst, 255), 0);
        else if (sbk == C1_SBK_CZEKA && sb_wynik != C1_SBP_GOTOWE) { /* prepared before an earlier start (0.8.5) */
            c1_tekst(o, C1_CZ_MALA_MOCNA, LEWO, y + 96, T("MokManager się nie pojawił? Uruchom ponownie z dysku, bez pendrive'a,"),
                     c1_kolor(m->akcent_tekst, 255), apl.szer - 2 * LEWO);
            c1_tekst(o, C1_CZ_MALA_MOCNA, LEWO, y + 114, T("i na niebieskim ekranie naciśnij klawisz w ciągu 10 sekund."),
                     c1_kolor(m->akcent_tekst, 255), apl.szer - 2 * LEWO);
        }
    }
}

static void rysuj_blad(struct c1_obraz *o, const struct c1_motyw *m)
{
    int pusty = cel == CEL_CALY && (wynik == C1_INST_BLAD_ZAPIS || wynik == C1_INST_BLAD_SPRAWDZ ||
                                    wynik == C1_INST_BLAD_PRZERWANE || wynik == C1_INST_BLAD_ODCZYT);
    c1_tekst(o, C1_CZ_TYTUL, LEWO, GORA + 26, T("Nie udało się"), c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 64, c1_inst_blad_tekst(wynik), c1_kolor(m->tekst, 255), apl.szer - 2 * LEWO);
    if (pusty)
        c1_tekst(o, C1_CZ_MALA, LEWO, GORA + 92, T("Dysk może być teraz pusty. Spróbuj jeszcze raz."),
                 c1_kolor(m->tekst3, 255), 0);
}

void rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    struct c1_przycisk p[2];
    switch (stan) {
    case S_SZUKAM:
        c1_tekst(o, C1_CZ_TEKST, LEWO, GORA + 20, T("Szukam dysków…"), c1_kolor(m->tekst2, 255), 0);
        break;
    case S_LISTA:
        rysuj_liste(o, m);
        break;
    case S_POTWIERDZ:
        rysuj_potwierdz(o, m);
        break;
    case S_POSTEP:
        rysuj_postep(o, m);
        break;
    case S_GOTOWE:
        rysuj_gotowe(o, m);
        break;
    case S_SB:
        rysuj_sb(o, m);
        break;
    case S_GDZIE:
        rysuj_gdzie(o, m);
        break;
    case S_OBOK:
        rysuj_obok(o, m);
        break;
    case S_BLAD:
        rysuj_blad(o, m);
        break;
    default:
        break;
    }
    przyciski(p);
    if (p[0].etykieta != NULL)
        c1_przycisk(o, m, &p[0], C1_CZ_TEKST_MOCNA, hover == 10, !(stan == S_LISTA && wybrany < 0) && !(stan == S_GDZIE && opcja < 0));
    if (p[1].etykieta != NULL) /* 0.14.8 step 1: the wiping button is the second one, active after "USUŃ" */
        c1_przycisk(o, m, &p[1], C1_CZ_TEKST_MOCNA, hover == 11, !(stan == S_POTWIERDZ && !potwierdzone()));
}
