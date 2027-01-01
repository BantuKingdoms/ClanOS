/* C1 przybornik — a client of the Bluetooth service (0.31.5, ADR 0127): gui (the pill's popover) and Ustawienia → Bluetooth share
 * it — the channel from nadzorca (BT_KANAL; again after the service starts anew), the state of the radio, the list of
 * devices and what the user asks of them. The list comes whole after every change and is taken when all of it is in, so a
 * half of it never shows. A device's name is text from the air: cleaned by the service, checked whole here again, never in a
 * log. Sender UID of every message checked (c1_odbierz_komunikat). */
#ifndef C1_BT_KLIENT_H
#define C1_BT_KLIENT_H

#include <stddef.h>
#include <stdint.h>

#include "c1_bt.h"
#include "c1_ikony.h"

struct c1_btk_urz {
    struct c1_bt_adres adr;
    int rodzaj, bity, wynik, bateria; /* C1_BT_R_*, C1_BT_U_*, C1_BT_W_*, 0..100 or -1 */
    char nazwa[C1_BT_NAZWA_MAKS + 1]; /* "": it has not said it */
};
struct c1_btk_lista {
    int stan, szuka, n, polaczone; /* BT_STAN */
    struct c1_btk_urz u[C1_BT_LISTA_MAKS];
};
struct c1_btk {
    const char *tag;            /* the log's (C1-GUI, C1-USTAWIENIA) */
    int fd;                     /* the channel to the service, -1 */
    struct c1_btk_lista l;      /* what to show */
    struct c1_btk_lista nowa;   /* the one that comes */
    int czeka;                  /* messages of it still to come; -1: none comes */
    int chce_szukac;            /* our wish to look around: said again to a new service */
    struct {
        uint32_t nr;            /* 0: no question */
        struct c1_bt_adres adr;
        int co, kod, wpisane;   /* C1_BT_P_*, the code, digits typed so far */
    } pytanie;
};
#define C1_BTK_START(t) { .tag = (t), .fd = -1, .czeka = -1 }

/* A new channel from nadzorca (the caller closes `fd`; it is duplicated). */
void c1_btk_kanal(struct c1_btk *k, int fd);
/* What the service said. Bits of the answer: what changed. */
#define C1_BTK_LISTA 1   /* the state or the list */
#define C1_BTK_PYTANIE 2 /* a question of the pairing: new, its digits, its end */
#define C1_BTK_KONIEC 4  /* the channel closed: nothing to show until a new one */
int c1_btk_odbierz(struct c1_btk *k);

void c1_btk_wlacz(struct c1_btk *k, int tak);
void c1_btk_szukaj(struct c1_btk *k, int tak);
void c1_btk_dzialaj(struct c1_btk *k, const struct c1_bt_adres *a, int co); /* C1_BT_D_* */
void c1_btk_odpowiedz(struct c1_btk *k, int tak); /* to the question that waits */

/* ---- for the eye ---- (in the user's language) */
int c1_btk_jest(const struct c1_btk *k);                        /* 1: there is an adapter */
const struct c1_btk_urz *c1_btk_znajdz(const struct c1_btk *k, const struct c1_bt_adres *a); /* NULL: not on the list */
const char *c1_btk_nazwa(const struct c1_btk_urz *u);           /* its name, or what it is ("Mysz") */
enum c1_ikona c1_btk_ikona(int rodzaj);
void c1_btk_stan(const struct c1_btk *k, char *buf, size_t n);  /* the radio: "Włączony", "Połączone urządzenia: 2" */
const char *c1_btk_wynik(int wynik);                            /* C1_BT_W_*: a sentence; "" for none */

#endif
