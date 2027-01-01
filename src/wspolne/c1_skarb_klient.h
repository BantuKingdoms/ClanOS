/* C1 — client side of skarbiec: ekran (settings), Notatki (the note). The channel comes from
 * nadzorca; replies must come from skarbiec's UID (SO_PASSCRED on our end) and pass c1_komunikat. */
#ifndef C1_SKARB_KLIENT_H
#define C1_SKARB_KLIENT_H

#include <stddef.h>

/* Reads object `id`, waiting up to `ms` ms. Returns its length (data in `buf`), -1 when it does not
 * exist or failed, -2 on timeout or a closed channel. *tryb = C1_SKARB_TRWALY / C1_SKARB_RAM when known. */
int c1_skarb_czytaj(int fd, int id, void *buf, size_t maks, int ms, int *tryb);

/* Sends a new version of object `id` (does not wait for the result). 0 or -1. */
int c1_skarb_zapisz(int fd, int id, const void *dane, size_t n);

/* Deletes object `id` (does not wait for the result). 0 or -1. */
int c1_skarb_usun(int fd, int id);

struct c1_komunikat;
/* Takes one pending reply without waiting: 1 = a result in *k (C1_KOM_SKARB_WYNIK: b = 0 or C1_MAG_* < 0,
 * c = the mode, and for passwords whether one is set and the seconds until the next attempt), 0 = nothing,
 * -1 = the channel is closed (stop using it). Anything else is dropped. */
int c1_skarb_wynik(int fd, struct c1_komunikat *k);

#endif
