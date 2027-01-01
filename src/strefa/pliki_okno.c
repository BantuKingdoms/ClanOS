/* C1 strefa — C1's window of files for a program in the zone (0.28.5, ADR 0105): a program that opens or saves a file
 * asks its agent, the agent asks here (OKNO on the files port, c1_pliki_strefy.h), nadzorca hears STREFA_OKNO with the
 * name made a name of C1. Its answer goes back as MIEJSCE (what the program saves now goes to the place the user picked:
 * the agent tells it with that number) or OKNO_KONIEC; a file to open comes as any file from C1 (pliki_do.c, tryb OKNO)
 * and ends the request too. One request at a time: another one meanwhile is refused here.
 * Under mz.zamek: the processor threads (pliki.c) and the main thread. */
#include <string.h>
#include <unistd.h>

#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "pliki.h"

enum { O_BRAK = 0, O_NOWE, O_U_NADZORCY };

static struct {
    int stan, rodzaj;
    uint32_t nr;
    char nazwa[C1_DOK_NAZWA];
} okno;
static struct c1_ps_ramka odp[2]; /* owed to the guest: the answer, the refusal of a second request (typ 0: none) */

static void odmow(uint32_t nr)
{
    odp[1] = (struct c1_ps_ramka){ .typ = C1_PS_OKNO_KONIEC, .nr = nr, .wynik = C1_OKNO_ODMOWA };
}

/* OKNO from the agent. */
void okno_ramka(const struct c1_ps_ramka *r)
{
    if (okno.stan != O_BRAK || odp[0].typ != 0) {
        odmow(r->nr);
        return;
    }
    okno.stan = O_NOWE;
    okno.rodzaj = (int)r->dodatek;
    okno.nr = r->nr;
    okno.nazwa[0] = '\0';
    if (r->nl > 0) {
        c1_dok_nazwa_popraw(r->nazwa, r->nl, okno.nazwa);
        if (strspn(okno.nazwa, "_") == strlen(okno.nazwa))
            strcpy(okno.nazwa, "Bez nazwy"); /* c1: bez tłumaczenia — imię pliku, nie napis okna */
    }
    obudz();
}

/* Main thread: the request to nadzorca. */
void okno_obsluz(void)
{
    size_t dl = strlen(okno.nazwa);
    struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_STREFA_OKNO, okno.nr, okno.rodzaj, (int32_t)dl, 0, 0, 0);
    int fd = -1;
    if (okno.stan != O_NOWE)
        return;
    if (dl > 0 && (fd = c1_memfd_z_danymi("c1-nazwa", okno.nazwa, dl)) < 0)
        return;
    if (c1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, fd) != 0)
        mz.nieznane++;
    if (fd >= 0)
        close(fd);
    okno.stan = O_U_NADZORCY;
    c1_log(TAG, "pliki: program chce %s plik — okno %u", okno.rodzaj == C1_OKNO_OTWORZ ? "otworzyć" : "zapisać", okno.nr);
}

/* STREFA_OKNO_ODP from nadzorca (the name's memfd). */
void okno_odp(const struct c1_komunikat *k, int fd)
{
    struct c1_ps_ramka r = { .typ = C1_PS_OKNO_KONIEC, .nr = k->obiekt, .wynik = (uint32_t)k->a };
    if (okno.stan != O_U_NADZORCY || k->obiekt != okno.nr)
        return;
    okno.stan = O_BRAK;
    if (k->a == C1_OKNO_MIEJSCE) {
        char nazwa[C1_DOK_NAZWA] = { 0 };
        if (fd >= 0 && c1_memfd_czytaj(fd, nazwa, (size_t)k->c) == 0 && c1_dok_nazwa_poprawna(nazwa, (size_t)k->c)) {
            r = (struct c1_ps_ramka){ .typ = C1_PS_MIEJSCE, .nr = (uint32_t)k->b, .nl = (uint8_t)k->c };
            memcpy(r.nazwa, nazwa, (size_t)k->c);
        } else {
            r.wynik = C1_OKNO_ODMOWA;
        }
    }
    c1_log(TAG, "pliki: okno %u — %s", k->obiekt, r.typ == C1_PS_MIEJSCE ? "miejsce wybrane"
                                                  : r.wynik == C1_OKNO_ANULOWANE ? "anulowane" : "odmowa");
    odp[0] = r;
}

/* A file picked to open goes to the guest: the request ends with it. */
void okno_plik(void)
{
    okno.stan = O_BRAK;
}

void okno_do_goscia(void)
{
    for (int i = 0; i < 2; i++)
        if (odp[i].typ != 0 && pliki_wolne() >= C1_PS_NAGLOWEK + 17 + C1_PS_NAZWA_MAKS && pliki_dopisz(&odp[i]) == 0)
            odp[i].typ = 0;
}

/* The agent went: its request with it (nadzorca's answer finds none). */
void okno_rozlacz(void)
{
    okno.stan = O_BRAK;
    odp[0].typ = odp[1].typ = 0;
}
