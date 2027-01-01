/* C1 Notatki — a text file of a USB stick opened where it is (0.30.0, ADR 0116): nadzorca brings a channel to the stick's
 * czytnik (PLIK_PENDRIVE on fd 5), Notatki ask it for the file's entry and its content, once, as they ask skarbiec, and let
 * the stick go. The text is a note that is not saved anywhere yet: the first change makes it a new note in Dokumenty ›
 * Notatki, under the file's name — the stick is never written. Part of Notatki (notatki.h). */
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "c1_jezyk.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_odbior.h"
#include "c1_teraz.h"
#include "c1_uslugi.h"
#include "notatki.h"

static struct c1_dok_wpis pliki[C1_DOK_MAKS], plik; /* the file being read (id 0: none) */
static uint8_t lista[C1_DOK_LISTA_MAKS];
static uint8_t bajty[MAKS_TEKST];
static uint32_t czeka; /* its number, before its entry is here */

static void koniec(const char *co)
{
    if (apl.kanaly[KANAL_PENDRIVE].fd >= 0)
        close(apl.kanaly[KANAL_PENDRIVE].fd);
    apl.kanaly[KANAL_PENDRIVE].fd = -1;
    czeka = plik.id = 0;
    komunikat = co;
}

static void popros(int typ, uint32_t id, int32_t a)
{
    struct c1_komunikat m = c1_komunikat_nowy((enum c1_komunikat_typ)typ, id, a, 0, 0, 0, 0);
    if (c1_kanal_wyslij(apl.kanaly[KANAL_PENDRIVE].fd, &m, sizeof m, -1) != 0)
        koniec(T("Nie udało się odczytać pliku z pendrive'a."));
}

void pendrive_plik(uint32_t id, int fd)
{
    koniec(NULL); /* an earlier one still on its way */
    if (fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
        close(fd);
        return;
    }
    apl.kanaly[KANAL_PENDRIVE].fd = fd;
    czeka = id;
    popros(C1_KOM_DOK_SPIS, 0, 0);
}

static void wpis_przyszedl(const struct c1_komunikat *k, int fd)
{
    uint32_t kosz;
    int n, i;
    if (c1_memfd_czytaj(fd, lista, (size_t)k->a) != 0 ||
        (n = c1_dok_lista_czytaj(lista, (size_t)k->a, pliki, C1_DOK_MAKS, &kosz)) < 0)
        n = 0;
    for (i = 0; i < n && pliki[i].id != czeka; i++)
        ;
    if (i == n || !c1_typ_tekstowy(pliki[i].typ)) {
        koniec(T("Notatki nie otworzą tego pliku."));
    } else if (pliki[i].rozmiar > MAKS_TEKST) {
        koniec(ZA_DUZY);
    } else {
        plik = pliki[i];
        if (plik.rozmiar > 0)
            popros(C1_KOM_DOK_CZYTAJ, plik.id, MAKS_TEKST);
        else
            koniec(T("Ten plik jest pusty."));
    }
}

static void tresc_przyszla(const struct c1_komunikat *k, int fd)
{
    struct notatka *n;
    if (zmiana > 0)
        zapisz();
    if (plik.id == 0 || k->obiekt != plik.id || (uint32_t)k->a > MAKS_TEKST)
        return;
    if (c1_memfd_czytaj(fd, bajty, (size_t)k->a) != 0) {
        koniec(T("Nie udało się odczytać pliku z pendrive'a."));
        return;
    }
    if ((n = dodaj_notatke()) == NULL) {
        koniec(T("Najwięcej 256 notatek. Usuń którąś, żeby dodać nową"));
        return;
    }
    if (tresc_ustaw(n, bajty, (size_t)k->a, (uint64_t)k->a) != 0) {
        wyjmij(n_nt - 1);
        koniec(ZA_DUZY);
        return;
    }
    n->wlasna = n->wczytana = n->z_pendrive = 1;
    n->zmieniono = (int64_t)c1_teraz(); /* on top, as a new note */
    memcpy(n->nazwa, plik.nazwa, sizeof n->nazwa);
    c1_log(TAG, "otwarto plik z pendrive'a (%u B)", n->dl);
    wybierz_indeks((int)(n - nt));
    uloz_liste();
    popraw_przewiniecie(1);
    koniec(T("Plik z pendrive'a. Zmiany zapiszą się jako nowa notatka."));
}

void pendrive_odbierz(void)
{
    for (int n = 0; n < 8 && apl.kanaly[KANAL_PENDRIVE].fd >= 0; n++) {
        struct c1_komunikat k;
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(apl.kanaly[KANAL_PENDRIVE].fd, C1_UID_CZYTNIK, C1_KIER_OD_SKARBCA, &k, &fd);
        if (w == C1_ODB_PUSTO)
            break;
        if (w == C1_ODB_KONIEC || (w == C1_ODB_JEST && k.typ == C1_KOM_DOK_WYNIK))
            koniec(T("Nie udało się odczytać pliku z pendrive'a."));
        else if (w == C1_ODB_JEST && k.typ == C1_KOM_DOK_LISTA && czeka != 0)
            wpis_przyszedl(&k, fd);
        else if (w == C1_ODB_JEST && k.typ == C1_KOM_DOK_TRESC)
            tresc_przyszla(&k, fd);
        if (fd >= 0)
            close(fd);
    }
    c1_apl_odswiez(&apl);
}
