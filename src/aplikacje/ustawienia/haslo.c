/* C1 Ustawienia — Hasło: whether the data has a password and where to set it. Since 0.13.0 step 6 (ADR 0061, D8: A) the
 * password is set, changed and switched off only on C1's security screen (Ctrl+Alt+Del → "Hasło", gui zabezpieczenia.c):
 * a window — this one too — never asks for C1's password, so a page drawn like it cannot either. M5e–0.13.0 step 5: the
 * form was here. The channel to skarbiec (fd 5) stays: the state of the vault, and Miejsce's requests. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "c1_jezyk.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "c1_skarb_klient.h"
#include "c1_uslugi.h"
#include "ustawienia.h"

#define KARTA_X TRESC_X
#define WNETRZE (KARTA_X + 16) /* the card's content */

static struct {
    int znane, wlaczone, tryb, usb;
} hs;
static int skarb = -1;

int haslo_start(void)
{
    if (fcntl(FD_SKARBIEC, F_GETFD) == 0 && fcntl(FD_SKARBIEC, F_SETFL, O_NONBLOCK) == 0)
        skarb = FD_SKARBIEC;
    return skarb;
}

void haslo_info(void)
{
    struct c1_komunikat m = c1_komunikat_nowy(C1_KOM_SKARB_INFO, 1, 0, 0, 0, 0, 0);
    if (skarb >= 0)
        c1_kanal_wyslij(skarb, &m, sizeof m, -1);
}

int skarbiec_kanal(void)
{
    return skarb;
}

void haslo_odbierz(void)
{
    for (int n = 0; n < 16 && skarb >= 0; n++) {
        struct c1_komunikat k;
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(skarb, C1_UID_SKARBIEC, C1_KIER_OD_SKARBCA, &k, &fd);
        if (fd >= 0)
            close(fd);
        if (w == C1_ODB_PUSTO)
            break;
        if (w == C1_ODB_KONIEC) {
            close(skarb);
            skarb = -1;
            break;
        }
        if (w != C1_ODB_JEST)
            continue;
        if (k.typ == C1_KOM_SKARB_MIEJSCE) /* the room for files: Miejsce (0.8.1, 0.8.5) */
            miejsce_dane(&k);
        if (k.typ == C1_KOM_SKARB_CZESC)
            miejsce_czesc(&k);
        if (k.typ != C1_KOM_SKARB_WYNIK)
            continue;
        hs.znane = 1;
        hs.tryb = k.c;
        hs.wlaczone = k.d & 1;
        hs.usb = (k.d & 2) != 0;
        if (k.a == C1_KOM_SKARB_POWIEKSZ)
            miejsce_wynik(&k);
        if (k.a == C1_KOM_SKARB_PODZIAL)
            miejsce_podzial();
        c1_apl_odswiez(&apl);
    }
}

/* One card: the state and its meaning; under it where the password is set (0.13.0 step 6). */
void haslo_rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    char buf[160];
    int32_t w = apl.szer - TRESC_X - 24, y = seg_y();
    uint32_t t2 = c1_kolor(m->tekst2, 255), t3 = c1_kolor(m->tekst3, 255);
    naglowek(o, m, T("Hasło"));
    if (skarb < 0 || (hs.znane && hs.tryb == C1_SKARB_RAM)) {
        c1_tekst(o, C1_CZ_TEKST, TRESC_X, y + 16, T("Nie znaleziono miejsca na dane (partycji C1-DANE)"), t2, 0);
        c1_tekst(o, C1_CZ_MALA, TRESC_X, y + 40, T("Hasło i zapis po wyłączeniu wymagają C1 zainstalowanego na dysku"), t3, 0);
        snprintf(buf, sizeof buf, T("(Instalator) albo pendrive'a z pliku c1-%s-usb.img.xz. Teraz dane są tylko w pamięci."),
                 C1_WERSJA);
        c1_tekst(o, C1_CZ_MALA, TRESC_X, y + 60, buf, t3, 0);
        return;
    }
    c1_zaokraglony(o, KARTA_X, (float)y, (float)w, 132, 10, c1_kolor(m->pole, 255));
    c1_obrys(o, KARTA_X, (float)y, (float)w, 132, 10, 1.0f, c1_kolor(m->tekst, 24));
    c1_ikona(o, C1_IK_KLODKA, WNETRZE, (float)y + 16, 18, c1_kolor(hs.wlaczone ? m->akcent_tekst : m->tekst2, 255));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, WNETRZE + 30, y + 31,
             !hs.znane ? T("Sprawdzam…") : hs.wlaczone ? T("Hasło przy włączaniu: włączone") : T("Hasło przy włączaniu: wyłączone"),
             c1_kolor(m->tekst, 255), 0);
    c1_tekst(o, C1_CZ_MALA, WNETRZE, y + 64,
             hs.wlaczone ? T("Dane są zaszyfrowane hasłem.") : T("Bez hasła dane są zaszyfrowane, ale bez ochrony przed"), t2, 0);
    if (!hs.wlaczone)
        c1_tekst(o, C1_CZ_MALA, WNETRZE, y + 82, hs.usb ? T("kradzieżą pendrive'a.") : T("kradzieżą komputera."), t2, 0);
    c1_tekst(o, C1_CZ_MALA, WNETRZE, y + 112, T("Zapomniane hasło oznacza założenie nowego konta."), t3, 0);
    c1_tekst(o, C1_CZ_TEKST, TRESC_X, y + 168, T("Hasło ustawisz, zmienisz albo wyłączysz na ekranie zabezpieczeń:"),
             c1_kolor(m->tekst, 255), w);
    c1_tekst(o, C1_CZ_TEKST_MOCNA, TRESC_X, y + 192, T("naciśnij Ctrl+Alt+Del i wybierz „Hasło”."), c1_kolor(m->akcent_tekst, 255), w);
    c1_tekst(o, C1_CZ_MALA, TRESC_X, y + 224, T("Okno, także to, nigdy nie prosi o hasło C1: tak strona nie podrobi tej prośby."),
             t3, w);
}

void haslo_loguj(void)
{
    c1_log(TAG, "hasło: %s, zmiana na ekranie zabezpieczeń (Ctrl+Alt+Del)", hs.wlaczone ? "włączone" : "wyłączone");
}

int haslo_tylko_pamiec(void)
{
    return skarb < 0 || (hs.znane && hs.tryb == C1_SKARB_RAM);
}

int haslo_na_pendrive(void)
{
    return skarb >= 0 && hs.znane && hs.usb;
}

const char *haslo_gdzie_dane(void)
{
    return skarb < 0 || (hs.znane && hs.tryb == C1_SKARB_RAM) ? T("tylko w pamięci (brak partycji C1-DANE)")
           : hs.znane && hs.usb                               ? T("zaszyfrowane na pendrivie C1 (partycja C1-DANE)")
           : hs.znane                                         ? T("zaszyfrowane na dysku komputera (C1-DANE)")
                                                              : "…";
}
