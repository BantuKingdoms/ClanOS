/* C1 instalator — C1 beside another system (0.14.8 step 2, ADR 0076): the modes C1_INST_OBOK and C1_INST_USUN (obok.c),
 * and what they use of main.c. */
#ifndef C1_INST_OBOK_H
#define C1_INST_OBOK_H

#include <stddef.h>
#include <stdint.h>

#include "c1_okno_zapisu.h"
#include "c1_uklad.h"

/* main.c */
extern const struct c1_okno *okno_zapisu; /* set: every write of the target is checked against it (pisz_cel) */
int pisz_cel(const void *b, size_t n, uint64_t off);
int zeruj(uint64_t off, uint64_t n);
int zapisz_efi(const struct c1_uklad *zr, uint64_t cel_off, int od, int do_);

/* C1 (the stick's C1-EFI `zr`) into the space of the disk's map that begins at MiB `mib`: a free space (no C1 on the disk
 * yet), or C1's own place with the free space next to it (C1 anew — its old data go). A C1_INST_* result. */
int obok_instaluj(int sektor, uint64_t mib, const struct c1_uklad *zr);

/* C1 away from the disk: the starts of its two partitions zeroed (the vault's keys with them), its two entries out of
 * the table. A C1_INST_* result. */
int obok_usun(int sektor);

#endif
