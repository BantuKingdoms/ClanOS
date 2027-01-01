/* C1 Instalator — the window of the installer (ADR 0018). It has no disks and no files: it asks
 * nadzorca for the list of disks (fd 4), shows it, takes the owner's confirmation (typing "USUŃ"
 * before a disk is wiped) and sends INST_START; nadzorca starts the writing program (instalator,
 * src/instalator/) and passes its progress back. After a finished install it may ask nadzorca to
 * power off or restart (nothing else). 0.7.0 (ADR 0022): it shows what runs on a disk and what is in the
 * other slot (A/B), and a Secure Boot screen: the state, and on request nadzorca prepares the C1 key
 * for MokManager (the owner confirms it there with a password on the next start). 0.10.5 step 1 (D3): it installs
 * only — for a disk with C1 a card sends the owner to Ustawienia → Aktualizacje (nadzorca opens it: OTWORZ_AKTUALIZACJE).
 * Sandbox: UID 204, like the other applications (memfd for the window, no paths).
 * Modules: instalacja.h. Documentation: docs/komponenty/instalator.md. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "c1_kanal.h"
#include "c1_klawiatura.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "c1_teraz.h"
#include "c1_uslugi.h"
#include "instalacja.h"

static int kanal = -1;
static double szukaj_o; /* 0.28.0: a disk came or went — the list again at this time (0: no) */
static struct { int32_t mib, rodzaj; } byl; /* the disk chosen before the list came again */

/* ---- nadzorca ---- */

static void wyslij(struct c1_komunikat k)
{
    if (kanal >= 0 && c1_kanal_wyslij(kanal, &k, sizeof k, -1) != 0)
        c1_log(TAG, "wysłanie do nadzorcy nieudane");
}

/* The tests click the link by this line (0.10.5 step 1). */
static void loguj_karte(void)
{
    if (karta_y() != KARTY_NIE_MA)
        c1_log(TAG, "aktualizacja jest w Ustawieniach; link %d,%d", LEWO + 48 + c1_tekst_szer(C1_CZ_MALA_MOCNA, AKT_LINK) / 2,
               karta_y() + 70);
}

/* The welcome screen's Instalator: where "Anuluj" / "Wróć" is (the tests). */
static void loguj_powrot(void)
{
    struct c1_przycisk b[2];
    if (!apl.w_powitaniu)
        return;
    przyciski(b);
    c1_log(TAG, "w ekranie powitalnym; powrót %d,%d", b[1].x + b[1].w / 2, b[1].y + PRZ_H / 2);
}

/* The map of disk `i` as the tests read it (0.14.8 step 1): its table and its segments as kind:MiB (B = BitLocker). */
static void loguj_mape(int i)
{
    const struct dysk *d = &dyski[i];
    char b[400];
    size_t p = 0;
    int j;
    b[0] = '\0';
    if (d->n_czesci != d->n_oczekiwane) { /* a segment lost on the way: no map rather than half of one */
        dyski[i].mapa = C1_MAPA_NIEZNANA;
        dyski[i].n_czesci = 0;
    }
    for (j = 0; j < d->n_czesci && p < sizeof b - 24; j++) {
        int w = snprintf(b + p, sizeof b - p, "%s%d:%d%s", j ? " " : "", (int)d->czesci[j].rodzaj, (int)d->czesci[j].mib,
                         (d->czesci[j].flagi & (int32_t)C1_CZ_FL_BITLOCKER) ? "B" : "");
        p += w > 0 ? (size_t)w : 0;
    }
    c1_log(TAG, "mapa dysku %d: stan %d, flagi %d, części %d [%s]; środek %d,%d", i + 1, (int)d->mapa, (int)d->mapa_flagi,
           (int)d->n_czesci, b, apl.szer / 2, dysk_y(i) + dysk_h(i) / 2);
}

/* The map of the disk just listed (0.14.8 step 1): INST_MAPA, then its segments one by one (INST_CZESC). */
static void mapa_komunikat(struct dysk *d, const struct c1_komunikat *k)
{
    if (k->typ == C1_KOM_INST_MAPA) {
        d->mapa = k->a;
        d->mapa_flagi = k->c;
        d->n_oczekiwane = k->b;
        d->n_czesci = 0;
    } else if (d->n_czesci < d->n_oczekiwane && d->n_czesci < (int)C1_MAPA_CZESCI) {
        d->czesci[d->n_czesci++] = (struct czesc){ k->a, k->b, k->c, k->d, k->e };
    }
}

/* All disks are known: the list, the disk chosen at first. */
static void lista_gotowa(const struct c1_komunikat *k)
{
    int i;
    zrodlo = k->b;
    raid = k->e;
    stan = S_LISTA;
    wybrany = najlepszy_dysk(); /* 0.28.0 (ADR 0102): where C1 takes nothing away */
    for (i = 0; i < n_dyskow; i++)
        if (byl.mib > 0 && dyski[i].mib == byl.mib && dyski[i].rodzaj == byl.rodzaj)
            wybrany = i;
    byl.mib = 0;
    /* the tests click by this line (the main button: its right end, whatever its label) */
    c1_log(TAG, "dyski: %d (system do skopiowania: %s%s); dysk 1 %d,%d co %d; przycisk %d,%d", n_dyskow,
           zrodlo == 1 ? "jest" : zrodlo == 2 ? "dwa pendrive'y C1" : "brak",
           zainstalowany() ? "; C1 działa z dysku" : "", apl.szer / 2, dysk_y(0) + dysk_h(0) / 2, dysk_h(0) + 8, apl.szer - LEWO - 24,
           przyciski_y() + PRZ_H / 2);
    for (i = 0; i < n_dyskow; i++) {
        char b[120];
        c1_log(TAG, "dysk %d: %d MiB, rodzaj %d, Clan C1: %s%s (wersja %d), ocena %d%s", i + 1, (int)dyski[i].mib,
               (int)dyski[i].rodzaj, dyski[i].c1 ? "tak" : "nie", dyski[i].zajety ? " (dane otwarte)" : "",
               (int)wersja_dysku(i), ocena_dysku(i, b, sizeof b), i == wybrany ? ", wybrany" : "");
        loguj_mape(i);
    }
    loguj_karte();
    loguj_powrot();
}

/* One message from nadzorca (disks, progress, result, Secure Boot). */
static void komunikat(const struct c1_komunikat *k)
{
    switch (k->typ) {
    case C1_KOM_INST_DYSK:
        if (stan == S_SZUKAM && (int)k->obiekt == n_dyskow + 1) {
            dyski[n_dyskow].mib = k->a;
            dyski[n_dyskow].rodzaj = k->b;
            dyski[n_dyskow].c1 = k->c;
            dyski[n_dyskow].sektor = k->d;
            dyski[n_dyskow].zajety = k->e;
            n_dyskow++;
        }
        break;
    case C1_KOM_INST_AB:
        if (stan == S_SZUKAM && (int)k->obiekt == n_dyskow && n_dyskow > 0) {
            dyski[n_dyskow - 1].ab_zapas = k->b;
            dyski[n_dyskow - 1].ab_slot = k->c;
            c1_log(TAG, "dysk %d: A/B — działa miejsce %c, zapasowa wersja %d", n_dyskow, k->c == 2 ? 'B' : 'A', (int)k->b);
        }
        break;
    case C1_KOM_INST_MAPA:
    case C1_KOM_INST_CZESC:
        if (stan == S_SZUKAM && (int)k->obiekt == n_dyskow && n_dyskow > 0)
            mapa_komunikat(&dyski[n_dyskow - 1], k);
        break;
    case C1_KOM_SB_STAN:
        sb = k->a;
        sbk = k->b;
        sb_prawdziwy = k->c;
        sb_wynik = k->d;
        /* the tests click by this line */
        c1_log(TAG, "secure boot: %s, klucz C1: %s%s; link %d,%d", sb == C1_SB_WL ? "włączony" : sb == C1_SB_WYL ? "wyłączony" : "nieznany",
               sbk == C1_SBK_JEST ? "wpisany" : sbk == C1_SBK_CZEKA ? "czeka na MokManagera" : "brak",
               sb_prawdziwy ? "" : " (wersja deweloperska)", LEWO + 20, przyciski_y() + 18);
        break;
    case C1_KOM_INST_LISTA:
        if (stan == S_SZUKAM && k->a == n_dyskow)
            lista_gotowa(k);
        break;
    case C1_KOM_INST_ZMIANA: /* 0.28.0: asked again when the list is on screen (zegar) */
        szukaj_o = c1_teraz();
        break;
    case C1_KOM_INST_POSTEP:
        if (stan == S_POSTEP) {
            if (k->a / 25 != procent / 25 || k->a == 100)
                c1_log(TAG, "postęp: %d%% (etap %d)", (int)k->a, (int)k->b);
            procent = k->a;
            etap = k->b;
        }
        break;
    case C1_KOM_INST_WYNIK:
        if (stan != S_POSTEP)
            break;
        wynik = k->a;
        wpis = k->d;
        stan = k->a == 0 ? S_GOTOWE : S_BLAD;
        c1_ramka_przyciski(apl.w_powitaniu ? C1_RAMKA_ZAMKNIJ : C1_RAMKA_WSZYSTKO);
        c1_log(TAG, "%s", k->a != 0 ? "błąd instalacji" : k->b == C1_INST_USUN ? "usunięto C1 z dysku" : "zainstalowano");
        if (k->a == 0 && k->b != C1_INST_USUN)
            c1_log(TAG, "wpis startowy „Clan C1”: %s", wpis == C1_WPIS_ZAPISANY ? "zapisany" : "brak — menu startowe");
        if (k->a != 0)
            c1_log(TAG, "kod %d", (int)k->a);
        break;
    default:
        break;
    }
}

static void odbierz(void)
{
    int j;
    for (j = 0; j < 32 && kanal >= 0; j++) {
        struct c1_komunikat k;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(kanal, 0, C1_KIER_OD_NADZORCY, &k, NULL);
        if (w == C1_ODB_PUSTO)
            return;
        if (w == C1_ODB_KONIEC)
            c1_koniec(TAG, "nadzorca zamknął kanał");
        if (w != C1_ODB_JEST) {
            c1_log(TAG, "odrzucono komunikat");
            continue;
        }
        komunikat(&k);
        c1_apl_odswiez(&apl);
    }
}

static void szukaj(void)
{
    if (wybrany >= 0 && wybrany < n_dyskow)
        byl.mib = dyski[wybrany].mib, byl.rodzaj = dyski[wybrany].rodzaj;
    szukaj_o = 0;
    stan = S_SZUKAM;
    n_dyskow = 0;
    wybrany = -1;
    wyslij(c1_komunikat_nowy(C1_KOM_INST_DYSKI, 0, 0, 0, 0, 0, 0));
}

static int zegar(void)
{
    if (szukaj_o > 0 && stan == S_LISTA && c1_teraz() >= szukaj_o) {
        c1_log(TAG, "dyski się zmieniły — szukam od nowa");
        szukaj();
        c1_apl_odswiez(&apl);
    }
    return -1; /* INST_ZMIANA and the user's clicks wake the window */
}

/* ---- input ---- */

/* "Usuń wszystko i zainstaluj" (0.14.8 step 1, D2: the second button, never the default — Enter does not press it);
 * step 2: also C1 anew in its place and "Usuń C1" (typed USUŃ), and C1 beside another system (S_OBOK, no typing). */
static void instaluj(void)
{
    static const int tryby[] = { [CEL_CALY] = C1_INST_INSTALUJ, [CEL_OBOK] = C1_INST_OBOK,
                                 [CEL_W_MIEJSCU_C1] = C1_INST_OBOK, [CEL_USUN] = C1_INST_USUN,
                                 [CEL_W_PARTYCJI] = C1_INST_OBOK };
    int32_t od = 0, mib = 0;
    if (!(stan == S_POTWIERDZ && potwierdzone()) && !(stan == S_OBOK && cel == CEL_OBOK))
        return;
    if (cel == CEL_W_PARTYCJI && (partycja < 0 || partycja >= dyski[wybrany].n_czesci))
        return;
    if (cel == CEL_W_PARTYCJI) /* 0.16.0 (ADR 0081): the partition's first MiB — nadzorca finds it by that */
        od = dyski[wybrany].czesci[partycja].od;
    else if (cel != CEL_CALY)
        miejsce_dysku(wybrany, &od, &mib);
    c1_log(TAG, "potwierdzono: %s na dysku %d (od %d MiB%s)", cel == CEL_USUN ? "usuwanie C1" : "instalacja", wybrany + 1,
           (int)od, cel == CEL_OBOK && domyslnie ? ", C1 domyślnie" : "");
    procent = 0;
    etap = 0;
    stan = S_POSTEP;
    if (apl.w_powitaniu) /* the welcome screen comes back only when the disk is done */
        c1_ramka_przyciski(0);
    wyslij(c1_komunikat_nowy(C1_KOM_INST_START, (uint32_t)wybrany + 1, tryby[cel], cel == CEL_USUN ? 0 : od,
                             cel == CEL_OBOK ? domyslnie : 0, 0, 0));
}

/* The confirmation with the typed USUŃ (the whole disk, C1 anew in its place, C1 away, C1 in a partition). */
static void do_potwierdzenia(void)
{
    struct c1_przycisk b[2];
    pole_dl = 0;
    stan = S_POTWIERDZ;
    przyciski(b); /* the tests click by this line */
    c1_log(TAG, "potwierdzenie: dysk %d; usuń i zainstaluj %d,%d, anuluj %d,%d (cel %d)", wybrany + 1, b[1].x + b[1].w / 2,
           b[1].y + PRZ_H / 2, b[0].x + b[0].w / 2, b[0].y + PRZ_H / 2, cel);
}

/* "Gdzie zainstalować C1?" (0.14.8 step 2): the places for the chosen disk; the first one that may be taken highlighted. */
static void do_gdzie(void)
{
    struct opcja p[OPCJE];
    struct c1_przycisk b[2];
    int32_t od = 0, mib = 0;
    int n = opcje(wybrany, p), r = miejsce_dysku(wybrany, &od, &mib);
    stan = S_GDZIE;
    for (opcja = 0; opcja < n && !p[opcja].dostepna; opcja++)
        ;
    przyciski(b); /* the tests click by this line */
    c1_log(TAG, "gdzie: dysk %d, miejsce %d (od %d MiB, %d MiB, BitLocker %d), opcji %d; opcja 1 %d,%d co %d; dalej %d,%d, wróć %d,%d",
           wybrany + 1, r, (int)od, (int)mib, bitlocker(wybrany), n, apl.szer / 2, opcja_y(0) + OPCJA_H / 2, OPCJA_H + 8,
           b[0].x + b[0].w / 2, b[0].y + PRZ_H / 2, b[1].x + b[1].w / 2, b[1].y + PRZ_H / 2);
}

/* "Dalej" on S_GDZIE: beside another system — its screen with the switch; the rest — the typed confirmation. */
static void dalej(void)
{
    struct opcja p[OPCJE];
    struct c1_przycisk b[2];
    int n = opcje(wybrany, p);
    if (opcja < 0 || opcja >= n || !p[opcja].dostepna)
        return;
    cel = p[opcja].cel;
    partycja = p[opcja].czesc;
    if (cel != CEL_OBOK) {
        do_potwierdzenia();
        return;
    }
    stan = S_OBOK;
    domyslnie = 0; /* the owner's D1: off unless turned on */
    przyciski(b);
    c1_log(TAG, "obok: dysk %d; przełącznik %d,%d; zainstaluj %d,%d, wróć %d,%d", wybrany + 1, LEWO + 18, przelacznik_y() + 14,
           b[0].x + b[0].w / 2, b[0].y + PRZ_H / 2, b[1].x + b[1].w / 2, b[1].y + PRZ_H / 2);
}

static void glowny(void)
{
    switch (stan) {
    case S_LISTA: {
        int32_t od, mib;
        if (wybrany < 0 || zrodlo != 1)
            return; /* a disk with C1 only "od nowa" — its update is in Ustawienia */
        cel = CEL_CALY;
        if (miejsce_dysku(wybrany, &od, &mib) != MIEJSCE_CALY) /* 0.14.8 step 2: another system on it */
            do_gdzie();
        else
            do_potwierdzenia();
        break;
    }
    case S_POTWIERDZ: /* Anuluj */
        c1_log(TAG, "anulowano: dysk %d", wybrany + 1);
        stan = S_LISTA;
        break;
    case S_GDZIE:
        dalej();
        break;
    case S_OBOK:
        instaluj();
        break;
    case S_GOTOWE:
        c1_log(TAG, "wyłączanie");
        wyslij(c1_komunikat_nowy(C1_KOM_WYLACZ, 0, 0, 0, 0, 0, 0));
        break;
    case S_BLAD:
        szukaj();
        break;
    case S_SB:
        if (sbk == C1_SBK_BRAK && sb_prawdziwy && sb != C1_SB_NIEZNANY) {
            c1_log(TAG, "secure boot: proszę o przygotowanie klucza C1");
            wyslij(c1_komunikat_nowy(C1_KOM_SB_KLUCZ, 0, 0, 0, 0, 0, 0));
        } else if (sbk == C1_SBK_CZEKA) {
            c1_log(TAG, "ponowne uruchamianie (klucz C1 dla MokManagera)");
            wyslij(c1_komunikat_nowy(C1_KOM_WYLACZ, 0, 1, 0, 0, 0, 0));
        }
        break;
    default:
        break;
    }
    c1_apl_odswiez(&apl);
}

static void drugi(void)
{
    if (stan == S_LISTA && apl.w_powitaniu)
        c1_apl_zamknij(&apl);
    if (stan == S_POTWIERDZ)
        instaluj();
    else if (stan == S_SB || stan == S_GDZIE)
        stan = S_LISTA;
    else if (stan == S_OBOK)
        do_gdzie();
    c1_apl_odswiez(&apl);
}

static int pod(int32_t x, int32_t y)
{
    struct c1_przycisk p[2];
    int32_t py = przyciski_y();
    int b;
    przyciski(p);
    if ((b = c1_przycisk_pod(p, 2, x, y)) >= 0)
        return 10 + b;
    if (stan == S_LISTA && sb >= 0 && x >= LEWO && x < LEWO + c1_tekst_szer(C1_CZ_TEKST, SB_LINK) && y >= py && y < py + PRZ_H)
        return 12;
    if (stan == S_GDZIE && x >= LEWO && x < apl.szer - LEWO) {
        struct opcja o[OPCJE];
        int n = opcje(wybrany, o);
        for (int j = 0; j < n; j++)
            if (y >= opcja_y(j) && y < opcja_y(j) + OPCJA_H)
                return 20 + j;
    }
    if (przelacznik_y() >= 0 && x >= LEWO && x < LEWO + 50 + c1_tekst_szer(C1_CZ_TEKST_MOCNA, PRZELACZNIK) &&
        y >= przelacznik_y() && y < przelacznik_y() + 28)
        return 14;
    if (karta_y() != KARTY_NIE_MA && (zrodlo != 1 || c1_przewijane_y(lista(), y) >= 0) && x >= LEWO + 48 && x < LEWO + 48 + c1_tekst_szer(C1_CZ_MALA_MOCNA, AKT_LINK) &&
        y >= karta_y() + 56 && y < karta_y() + 84)
        return 13;
    if (stan == S_LISTA && zrodlo == 1 && x >= LEWO && x < apl.szer - LEWO && c1_przewijane_y(lista(), y) >= 0)
        for (int i = 0; i < n_dyskow; i++)
            if (y >= dysk_y(i) && y < dysk_y(i) + dysk_h(i))
                return i;
    return -1;
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk_nr)
{
    int p = rodzaj == C1_WSK_WYJSCIE ? -1 : pod(x, y);
    if (p != hover) {
        hover = p;
        c1_apl_odswiez(&apl);
    }
    if (rodzaj != C1_WSK_PUSZCZENIE || przycisk_nr != C1_PRZYCISK_LEWY)
        return;
    if (p == 10)
        glowny();
    else if (p == 11)
        drugi();
    else if (p == 13) {
        c1_log(TAG, "otwieram Ustawienia → Aktualizacje");
        wyslij(c1_komunikat_nowy(C1_KOM_OTWORZ_AKTUALIZACJE, 0, 0, 0, 0, 0, 0));
    } else if (p == 12) {
        struct c1_przycisk b[2];
        stan = S_SB;
        przyciski(b);
        c1_log(TAG, "secure boot: ekran; przycisk %d,%d, wróć %d,%d", b[0].x + b[0].w / 2, b[0].y + PRZ_H / 2,
               b[1].x + b[1].w / 2, b[1].y + PRZ_H / 2);
        c1_apl_odswiez(&apl);
    }
    else if (p == 14) {
        domyslnie = !domyslnie;
        c1_log(TAG, "przełącznik „%s”: %s", PRZELACZNIK, domyslnie ? "włączony" : "wyłączony");
        c1_apl_odswiez(&apl);
    } else if (p >= 20 && stan == S_GDZIE) {
        struct opcja o[OPCJE];
        if (p - 20 < opcje(wybrany, o) && o[p - 20].dostepna) {
            opcja = p - 20;
            c1_log(TAG, "gdzie: wybrano %d (cel %d)", opcja + 1, o[opcja].cel);
            c1_apl_odswiez(&apl);
        }
    }
    else if (p >= 0 && p < n_dyskow && stan == S_LISTA) {
        wybrany = p;
        c1_apl_odswiez(&apl);
        loguj_karte();
    }
}

/* 0.28.0: more disks than fit. */
static void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    (void)x, (void)dx;
    if (stan == S_LISTA && zrodlo == 1 && c1_przewijane_y(lista(), y) >= 0 && c1_przewijane_ruch(lista(), dy, DYSK_H + 8))
        c1_apl_odswiez(&apl);
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    if (wartosc == 0)
        return;
    if (kod == KEY_ESC && (stan == S_POTWIERDZ || stan == S_SB || stan == S_GDZIE || stan == S_OBOK)) {
        stan = S_LISTA;
    } else if (kod == KEY_ESC && stan == S_LISTA && apl.w_powitaniu) {
        c1_apl_zamknij(&apl);
    } else if (kod == KEY_ENTER) {
        if (stan != S_POTWIERDZ) /* 0.14.8 step 1: Enter never wipes a disk */
            glowny();
        return;
    } else if (stan == S_POTWIERDZ) {
        if (!c1_pole_klawisz(pole, &pole_dl, sizeof pole - 1, kod, mody))
            return;
    } else {
        return;
    }
    c1_apl_odswiez(&apl);
}

int main(int argc, char **argv)
{
    apl.tag = TAG;
    apl.numer = C1_APL_INSTALACJA;
    apl.szer = 640;
    apl.wys = 520; /* 0.14.8 step 1: the cards with the map are taller */
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    apl.przewin = przewin;
    apl.zegar = zegar;
    apl.w_powitaniu = argc > 1 && strcmp(argv[1], "powitanie") == 0; /* nadzorca: URUCHOM b (0.28.0, ADR 0101) */
    if (fcntl(FD_NADZORCA, F_GETFD) == 0 && fcntl(FD_NADZORCA, F_SETFL, O_NONBLOCK) == 0)
        kanal = FD_NADZORCA;
    else
        c1_log(TAG, "brak kanału do nadzorcy");
    apl.kanaly[0].fd = kanal; /* disks, progress, Secure Boot */
    apl.kanaly[0].dane = odbierz;
    szukaj();
    c1_apl_uruchom(&apl);
}
