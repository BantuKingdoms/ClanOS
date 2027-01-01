/* C1 skarbiec — the password (ADR 0017): unlocking the vault from the login screen, setting / changing /
 * removing it from Ustawienia, and the limit of attempts (counted here, whatever a client does). The password
 * never reaches the log and is wiped from memory after use. Since 0.29.0 (ADR 0109) the login screen also stands over an
 * open vault — the session locked while the computer slept: the password is checked the same way, and nadzorca hears from
 * skarbiec itself that it was right. Part of skarbiec (skarbiec.h). */
#include <string.h>

#include "c1_komunikat.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_teraz.h"
#include "monocypher.h"
#include "skarbiec.h"

static int zle_proby;         /* wrong passwords in a row */
static double nastepna_proba; /* CLOCK_MONOTONIC: no attempt before this (grows after wrong ones) */

int haslo_ustawione(void)
{
    return zablokowany || (trwaly && mag.haslo);
}

int sekund_do_proby(void)
{
    double d = nastepna_proba - c1_teraz();
    return d <= 0 ? 0 : (int)d + 1;
}

/* After a wrong password: from the third one on, 5 s, 10 s, 20 s … up to 5 minutes. */
static void zla_proba(void)
{
    int n = ++zle_proby;
    double przerwa = n < 3 ? 0 : 5.0 * (double)(1u << (n - 3 < 6 ? n - 3 : 6));
    if (przerwa > C1_HASLO_PRZERWA)
        przerwa = C1_HASLO_PRZERWA;
    nastepna_proba = c1_teraz() + przerwa;
    c1_log(TAG, "złe hasło (%d. raz z rzędu)%s", n, przerwa > 0 ? " — następna próba za chwilę" : "");
}

/* A password from a sealed memfd: 1..C1_HASLO_MAKS bytes, no NUL inside → NUL-terminated in `h`. */
static int czytaj_haslo(int fd, size_t dl, char *h)
{
    if (dl < 1 || dl > C1_HASLO_MAKS || c1_memfd_czytaj(fd, h, dl) != 0 || memchr(h, '\0', dl) != NULL) {
        crypto_wipe(h, C1_HASLO_MAKS + 1);
        return -1;
    }
    h[dl] = '\0';
    return 0;
}

/* The vault is open and has a password: is it this one (after sleep: does it give the key back)? Then nadzorca opens the session that was locked over it. */
static int odblokuj_sesje(int fd, size_t dl)
{
    char h[C1_HASLO_MAKS + 1];
    int r;
    if (sekund_do_proby() > 0)
        return C1_MAG_HASLO;
    if (czytaj_haslo(fd, dl, h) != 0)
        return C1_MAG_ARG;
    r = klucz_spi() ? klucz_przywroc(h, sterowanie_wykonaj) : c1_mag_sprawdz_haslo(&mag, h);
    crypto_wipe(h, sizeof h);
    if (r == C1_MAG_OK) {
        zle_proby = 0;
        c1_log(TAG, "hasło dobre — sesja może wrócić");
        do_nadzorcy(c1_komunikat_nowy(C1_KOM_BLOKADA, 0, 0, 0, 0, 0, 0));
    } else if (r == C1_MAG_HASLO) {
        zla_proba();
    }
    return r;
}

int haslo_odblokuj(int fd, size_t dl)
{
    char h[C1_HASLO_MAKS + 1];
    int r;
    if (!zablokowany)
        return trwaly && mag.haslo ? odblokuj_sesje(fd, dl) : trwaly ? C1_MAG_OK : C1_MAG_ARG;
    if (sekund_do_proby() > 0)
        return C1_MAG_HASLO;
    if (czytaj_haslo(fd, dl, h) != 0)
        return C1_MAG_ARG;
    r = c1_mag_otworz(&mag, &dysk, h);
    crypto_wipe(h, sizeof h);
    if (r == C1_MAG_OK) {
        zablokowany = 0;
        trwaly = 1;
        zle_proby = 0;
        c1_log(TAG, "magazyn odblokowany: %d obiektów", mag.n_wpisow);
        ob_po_otwarciu();
        dok_po_otwarciu();
        zglos_stan();
    } else if (r == C1_MAG_HASLO) {
        zla_proba();
    } else if (r == C1_MAG_USZKODZONY || r == C1_MAG_IO) {
        /* The right password, the data cannot be read: not an endless "wrong password" — the session goes on in
         * memory, the partition is left as it is (nothing written; the next start tries again). */
        zablokowany = 0;
        c1_log(TAG, "odblokowanie: %s — partycja zostaje nietknięta, dane tylko w pamięci", c1_mag_opis(r));
        zglos_stan();
        r = C1_MAG_USZKODZONY;
    } else {
        c1_log(TAG, "odblokowanie: %s", c1_mag_opis(r));
    }
    return r;
}

int haslo_zmien(int fd, size_t dl)
{
    char b[2 * C1_HASLO_MAKS + 2], *nowe;
    size_t n1, n2;
    int r;
    if (!trwaly)
        return zablokowany ? C1_MAG_HASLO : C1_MAG_ARG;
    if (sekund_do_proby() > 0)
        return C1_MAG_HASLO;
    if (dl < 2 || dl > sizeof b || c1_memfd_czytaj(fd, b, dl) != 0 || b[dl - 1] != '\0') {
        crypto_wipe(b, sizeof b);
        return C1_MAG_ARG;
    }
    n1 = strnlen(b, dl);
    if (n1 >= dl - 1 || n1 > C1_HASLO_MAKS) {
        crypto_wipe(b, sizeof b);
        return C1_MAG_ARG;
    }
    nowe = b + n1 + 1;
    n2 = strnlen(nowe, dl - n1 - 1);
    if (n1 + 1 + n2 + 1 != dl || n2 > C1_HASLO_MAKS || (n2 > 0 && n2 < 4)) {
        crypto_wipe(b, sizeof b);
        return C1_MAG_ARG;
    }
    r = c1_mag_sprawdz_haslo(&mag, n1 ? b : NULL);
    if (r == C1_MAG_OK) {
        zle_proby = 0;
        r = c1_mag_zmien_haslo(&mag, n2 ? nowe : NULL);
        c1_log(TAG, "%s", r != C1_MAG_OK ? "zmiana hasła nieudana" : n2 ? "hasło ustawione" : "hasło wyłączone");
        if (r == C1_MAG_OK)
            zglos_stan(); /* 0.11.5: nadzorca tells gui whether the Start menu offers "Zablokuj" */
    } else if (r == C1_MAG_HASLO) {
        zla_proba();
    }
    crypto_wipe(b, sizeof b);
    return r;
}
