/* C1 — receiving one checked message (0.6.0). The same four checks were repeated in every program
 * (18 places): the packet is whole, it comes from the expected UID (SO_PASSCRED), it is a valid
 * c1_komunikat for the channel's direction, and it carries a descriptor exactly when its type
 * says so. Here once, so that no receiver forgets one of them. */
#ifndef C1_ODBIOR_H
#define C1_ODBIOR_H

#include <sys/types.h>

#include "c1_komunikat.h"

enum c1_odbior_wynik {
    C1_ODB_JEST = 1,       /* *k is a valid message (and *fd its descriptor, if it has one) */
    C1_ODB_PUSTO = 0,      /* nothing to read now */
    C1_ODB_KONIEC = -1,    /* the channel is closed or broken: stop using it */
    C1_ODB_ODRZUCONY = -2, /* a packet came but was rejected (wrong sender, invalid, extra fd) */
};

/* Receives one packet from channel `gniazdo` (non-blocking use: C1_ODB_PUSTO when empty).
 * `uid` = the only accepted sender. With `fd` == NULL messages that carry a descriptor are
 * rejected; otherwise *fd = the descriptor (or -1). Descriptors of rejected packets are closed. */
enum c1_odbior_wynik c1_odbierz_komunikat(int gniazdo, uid_t uid, enum c1_kanal_kierunek kier, struct c1_komunikat *k, int *fd);

#endif
