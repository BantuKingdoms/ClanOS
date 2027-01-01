/* C1 — the file system of a USB stick, whichever it has (0.30.0, ADR 0116): FAT12/16/32 (c1_fat.h), exFAT (c1_exfat.h) or
 * NTFS (c1_ntfs.h), at the start of the stick or in the first partition that holds one. One set of functions for czytnik and
 * for the tests; a further file system is a further row here. Read only. Times come out in UTC. */
#ifndef C1_WOLUMIN_H
#define C1_WOLUMIN_H

#include <stdint.h>

#include "c1_dokument.h"
#include "c1_exfat.h"
#include "c1_fat.h"
#include "c1_ntfs.h"
#include "c1_pendrive.h"

struct c1_wolumin {
    int rodzaj; /* 12, 16, 32, C1_WOL_EXFAT, C1_WOL_NTFS (c1_pendrive.h: c1_pen_system); 0: none */
    union {
        struct fat fat;
        struct exfat exfat;
        struct ntfs ntfs;
    } u;
    union {
        struct fat_kursor fat;
        struct exfat_kursor exfat;
    } kursor; /* where the last reading of a file stopped (NTFS: inside) */
};

/* What a file or a folder is on its volume: only c1_wolumin.c looks inside. All zeros: the root folder. */
struct c1_wol_plik {
    uint64_t poczatek; /* the first cluster, or the record (NTFS) */
    uint64_t rozmiar;
    uint64_t zapisane; /* exFAT */
    int ciagly;        /* exFAT */
};

struct c1_wol_wpis {
    uint64_t polozenie; /* tells it apart on this volume */
    int folder;
    struct c1_wol_plik plik; /* plik.rozmiar of a folder: not a size to show */
    int64_t czas;       /* last change, seconds since 1970 (UTC), 0 when none */
    char nazwa[C1_DOK_NAZWA];
};

/* 0, or NOSNIK_BLAD_* (FORMAT: none of these file systems). */
int c1_wolumin_otworz(struct c1_wolumin *v, const struct c1_nosnik *n);
uint32_t c1_wolumin_klaster(const struct c1_wolumin *v); /* bytes per cluster */
/* The volume's label as a C1 name; "" when it has none. */
int c1_wolumin_etykieta(struct c1_wolumin *v, char out[C1_DOK_NAZWA]);
/* Calls `kazdy` for every entry of a folder that is to be shown (`folder` NULL: the root); it returns 0 to go on. */
int c1_wolumin_folder(struct c1_wolumin *v, const struct c1_wol_plik *folder,
                      int (*kazdy)(void *ctx, const struct c1_wol_wpis *w), void *ctx);
/* At most `ile` bytes from byte `od` of a file, piece after piece (at most 64 KiB) to `pisz`. */
int c1_wolumin_czytaj(struct c1_wolumin *v, const struct c1_wol_plik *p, uint64_t od, uint32_t ile,
                      int (*pisz)(void *ctx, const void *buf, uint32_t n), void *ctx);
/* Something else wrote to the stick: nothing read before is kept. */
void c1_wolumin_zapomnij(struct c1_wolumin *v);

#endif
