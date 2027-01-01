/* C1 — what C1 changes on a USB stick (0.30.0, ADR 0116): a new folder, a new file, a name, deleting — on FAT16, FAT32 (c1_fat_zapis.h)
 * and exFAT (c1_exfat_zapis.h). One set of functions for pisarz, the rescue report (instalator) and the tests. What exists on
 * the stick is never overwritten: a taken name becomes "name (2)".
 * A folder is told by the way to it: the places (c1_wol_wpis.polozenie) of the folders entered, from the main one down; every
 * step is looked up on the stick again, so an old way is an error (NOSNIK_BLAD_BRAK), never a write elsewhere.
 * Pure: host test (test_zapis.c), fuzzing (fuzz_zapis.c). */
#ifndef C1_ZAPIS_H
#define C1_ZAPIS_H

#include <stdint.h>

#include "c1_dokument.h"
#include "c1_exfat_zapis.h"
#include "c1_fat_zapis.h"
#include "c1_pendrive.h"
#include "c1_pisak.h"

struct c1_zapis {
    int rodzaj; /* 16, 32, C1_WOL_EXFAT */
    int trwa;   /* the volume is marked as being changed */
    int zepsuty; /* the stick failed in the middle: the mark stays, Windows offers to check it */
    union {
        struct fat_zapis fat;
        struct exfat_zapis exfat;
    } u;
    struct exfat_miejsce droga[C1_PEN_GLEBOKOSC + 1]; /* FAT: only plik.klaster */
    int poziom;
    struct {
        int jest;
        uint64_t rozmiar, zapisane;
        uint32_t pierwszy, klaster, w; /* its first cluster, the one written now, how much of it */
        char nazwa[C1_DOK_NAZWA];
        struct c1_zap_czas czas;
    } plik; /* the file being written */
    uint64_t polozenie; /* of the entry made last */
};

/* 0, or NOSNIK_BLAD_* (TYLKO: C1 only reads this file system — FAT12, NTFS). */
int c1_zapis_otworz(struct c1_zapis *z, const struct c1_pisak *p);
/* `czas`: seconds since 1970 (UTC). The new entry's place: z->polozenie. */
int c1_zapis_folder(struct c1_zapis *z, const uint64_t *droga, int n, const char *nazwa, int64_t czas);
/* A file of `rozmiar` bytes begins: all its room is taken now (or none: NOSNIK_BLAD_MIEJSCE). Its entry — z->plik.jest = 0,
 * z->polozenie — is made after its last byte (an empty one: at once). */
int c1_zapis_plik(struct c1_zapis *z, const uint64_t *droga, int n, const char *nazwa, uint64_t rozmiar, int64_t czas);
int c1_zapis_dopisz(struct c1_zapis *z, const void *buf, uint32_t n);
void c1_zapis_porzuc(struct c1_zapis *z); /* the file begun is not wanted: its room is free again */
/* Another name for the last entry of the way (n ≥ 1); NOSNIK_BLAD_ZAJETA when another one there has it. */
int c1_zapis_nazwij(struct c1_zapis *z, const uint64_t *droga, int n, const char *nazwa);
/* Deletes the last entry of the way (n ≥ 1), a folder with all it holds. */
int c1_zapis_usun(struct c1_zapis *z, const uint64_t *droga, int n);
int c1_zapis_zamknij(struct c1_zapis *z); /* everything is on the stick */

/* A time (UTC) as a stick keeps it: Polish local time. */
struct c1_zap_czas c1_zap_czas_z(int64_t utc);

#endif
