/* C1 — the write window (0.14.8 step 2, ADR 0076): the only sectors of a disk with another system that the writing
 * program may change when it installs C1 beside that system, puts C1 anew in C1's own place or takes C1 away.
 *
 * Three parts at most, in disk sectors (the disk's logical sector):
 *   1. from LBA 1 to the first segment of the map — the main GPT header and its entries (never LBA 0: the MBR stays);
 *   2. the segments C1 may take — the chosen free space (OBOK), a partition made for C1 with the free space next to it
 *      (OBOK into a partition, ADR 0081), or C1's two partitions with the free space next to them (OD_NOWA on a disk
 *      shared with another system, USUN);
 *   3. from the end of the last segment of the map to the end of the disk — the GPT's copy and its entries.
 * No partition of the map lies in part 1 or 3 (the map's segments cover the usable range in order, c1_mapa_sprawdz).
 *
 * Two layers use it: nadzorca builds the device the writing program gets from it — device-mapper "linear" over the
 * parts, "error" between them, so the kernel refuses any other sector (nadzorca: inst_okno.c) — and the writing program
 * checks each of its writes against it before pwrite (c1_okno_pozwala). Pure: tested in testy/host/test_gpt_obok.c. */
#ifndef C1_OKNO_ZAPISU_H
#define C1_OKNO_ZAPISU_H

#include <stdint.h>

#include "c1_mapa.h"

#define C1_OKNO_CZESCI 3
#define C1_OKNO_MIN_MIB 16384u /* the owner's D3 (A): C1 beside another system takes a free space of at least 16 GiB */

struct c1_okno {
    uint32_t sektor;
    uint64_t sektory;
    int n;
    struct {
        uint64_t od, dl; /* sectors; in order, never touching (touching parts are one) */
    } c[C1_OKNO_CZESCI];
};

/* The window for the segments a..b (indexes into d->c, a <= b) of the map of a disk with a GPT read whole
 * (C1_MAPA_GPT, no flag). 0, or -1 (another kind of map, indexes out of range). */
int c1_okno_zbuduj(const struct c1_mapa_dysk *d, int a, int b, struct c1_okno *o);

/* 1 when bytes [bajt, bajt + n) lie inside one part of the window (n > 0), else 0. */
int c1_okno_pozwala(const struct c1_okno *o, uint64_t bajt, uint64_t n);

/* C1's place on disk d: its one C1-EFI and one C1-DANE with only free space between them → *a, *b (the segments;
 * `z_wolnym`: also the free space just before and after). A lone one of the two is what is left of a C1 (C1-DANE deleted
 * in Windows, 0.28.0): its place too. 0, or -1: none, two of a kind, or something else between. */
int c1_okno_miejsce_c1(const struct c1_mapa_dysk *d, int z_wolnym, int *a, int *b);

/* The largest free space of disk d (a GPT read whole, no C1 on it): its segment, or -1 none. */
int c1_okno_najwieksze_wolne(const struct c1_mapa_dysk *d);

/* A partition C1 may take whole (0.16.0, ADR 0081): partition i of disk d (no C1 on it) with Microsoft's basic data type —
 * "Windows" (NTFS) or "partycja z danymi" (FAT, exFAT) — not encrypted with BitLocker and, when NTFS, neither the first
 * nor the largest NTFS partition of the disk (Windows puts itself first; a data partition D: may be larger); with the free space just before and after it at least
 * C1_OKNO_MIN_MIB in whole MiB. Its segments → *a, *b (i with that free space). 0, or -1: not one C1 may take. Its files
 * go: the window asks for the typed USUŃ. */
int c1_okno_partycja(const struct c1_mapa_dysk *d, int i, int *a, int *b);

/* The segments a job takes — both nadzorca and the writing program pick them by this one rule. `usun`: C1's place
 * (c1_okno_miejsce_c1 without free space). Else the space that begins at MiB `mib`: a free space (MiB-aligned, no C1 on
 * the disk; *zastap = 0), a partition C1 may take (c1_okno_partycja, *zastap = 2: its entry replaced), or C1's own place
 * with the free space next to it (*zastap = 1: C1 anew, its old entries replaced). 0, or -1: no such space. */
int c1_okno_wybierz(const struct c1_mapa_dysk *d, int usun, uint64_t mib, int *a, int *b, int *zastap);

#endif
