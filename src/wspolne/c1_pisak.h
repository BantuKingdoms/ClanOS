/* C1 — writing onto a USB stick (0.30.0, ADR 0116): what the writers of FAT and exFAT (c1_fat_zapis.h, c1_exfat_zapis.h)
 * stand on. Every byte goes through `pisz`, never beyond the stick's end; a table of the file system (the FAT, the map of
 * used clusters) is held 64 KiB at a time and written back when another part is needed. Pure: the stick is a block device
 * in pisarz, memory in the host tests and fuzzing. */
#ifndef C1_PISAK_H
#define C1_PISAK_H

#include <stdint.h>

#include "c1_partycje.h"

#define NOSNIK_BLAD_BRAK (-32)    /* no such entry, folder or file being written */
#define NOSNIK_BLAD_DUZY (-33)    /* FAT: a file of 4 GB or more */
#define NOSNIK_BLAD_ZAJETA (-40)  /* a new name another entry of the folder has */
#define NOSNIK_BLAD_MIEJSCE (-37) /* no room for it (c1_pendrive.h: C1_PEN_BLAD_*) */
#define NOSNIK_BLAD_ZAPIS (-38)   /* the stick refused the bytes (removed, a write-protected card) */
#define NOSNIK_BLAD_TYLKO (-39)   /* a file system C1 only reads */

struct c1_pisak {
    struct c1_nosnik n;                                               /* reading, its ctx, the size */
    int (*pisz)(void *ctx, uint64_t od, const void *buf, uint32_t n); /* 0, or -1 */
    int (*synchronizuj)(void *ctx);                                   /* 0, or -1: what was written is on the stick */
};

int c1_pisak_pisz(const struct c1_pisak *p, uint64_t od, const void *buf, uint32_t n);
int c1_pisak_zera(const struct c1_pisak *p, uint64_t od, uint64_t n);
int c1_pisak_synchronizuj(const struct c1_pisak *p);

#define C1_TABLICA_OKNO (64u << 10)
struct c1_tablica {
    uint64_t od;     /* where it starts on the stick */
    uint64_t bajty;  /* its length */
    int kopii;       /* one after another, `bajty` each: all written, the first one read */
    uint8_t b[C1_TABLICA_OKNO];
    uint64_t okno;   /* what of the table is in b */
    uint32_t dl;
    int jest, zmienione;
    uint32_t zm_od, zm_do; /* what of b was changed */
};

/* The `n` bytes (1, 2 or 4) at `od` of the table, in the window: *p points at them. Changed ones: `zmiana` = 1. */
int c1_tablica_daj(const struct c1_pisak *p, struct c1_tablica *t, uint64_t od, uint32_t n, int zmiana, uint8_t **w);
int c1_tablica_oproznij(const struct c1_pisak *p, struct c1_tablica *t); /* the changes onto the stick */

#endif
