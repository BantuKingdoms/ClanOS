/* C1 — the seccomp filters of the sandbox (c1_klatka.h) as classic BPF programs: made from a profile, loaded by
 * c1_klatka.c. Pure: no system call here, so a host test runs the programs (testy/host/test_filtr.c). */
#ifndef C1_FILTR_H
#define C1_FILTR_H

#include <linux/filter.h>

#include "c1_klatka.h"

#define C1_FILTR_MAKS 512

struct c1_filtr {
    struct sock_filter k[C1_FILTR_MAKS];
    unsigned n;
    int za_dlugi; /* it did not fit: never loaded */
};

/* The numbers every program may use whatever its arguments (scripts/sprawdz-wywolania.py reads them too). */
extern const long c1_filtr_baza[];
extern const unsigned c1_filtr_baza_ile;

/* The allow list of a profile: the calls every program needs, the profile's own, both with their conditions; any other
 * call ends in SIGSYS. 0, or -1 when it does not fit. */
int c1_filtr_profilu(struct c1_filtr *f, const struct c1_profil *p);

/* 0.29.5 (ADR 0112): the list of nadzorca, which every process it starts inherits — its own calls (`wlasny`) and all that
 * any of the `n` sandboxes in `profile` lets through, each call and each condition once; `p` points into the two tables.
 * 0, or -1 when they do not fit. */
#define C1_SUMA_WYWOLAN 128
#define C1_SUMA_WARUNKOW 192
struct c1_filtr_suma {
    long wywolania[C1_SUMA_WYWOLAN];
    struct c1_warunek warunki[C1_SUMA_WARUNKOW];
    struct c1_profil p;
};
int c1_filtr_suma(struct c1_filtr_suma *s, const struct c1_profil *wlasny, const struct c1_profil *profile, unsigned n);

/* The second filter, of a running service: everything the first one allows but execve and execveat. */
void c1_filtr_bez_execve(struct c1_filtr *f);

#endif
