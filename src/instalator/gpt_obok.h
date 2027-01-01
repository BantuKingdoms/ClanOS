/* C1 instalator — C1 in someone else's partition table (0.14.8 step 2, ADR 0076): the two entries of C1 (C1-EFI,
 * C1-DANE) added to the GPT of a disk with another system, or taken away from it, every other byte of the table as it was.
 *
 * The table is read whole first (c1_gpt_tablica_czytaj): both headers checked (c1_gpt_nagl_sprawdz) and consistent with
 * each other, both copies of the entries the same and matching their CRC — anything else and C1 changes nothing (the
 * Instalator offers only "the whole disk" then). The change (c1_gpt_zmien) is made in memory: the entries, then the two
 * CRCs of each header; the writing program writes the copy first, then the main table (an interruption leaves the old
 * main table: the disk as before, C1 not on it). Where C1 goes in the free space (c1_gpt_obok_uklad): C1-EFI
 * (C1_GPT_EFI_MIB) at its start, C1-DANE the rest — the whole free space (the owner's D3: A).
 * Pure: the bytes come through the callback of gpt_czytaj.h. Tested in testy/host/test_gpt_obok.c (sfdisk reads the
 * result), fuzzed in fuzz_gpt.c. */
#ifndef C1_GPT_OBOK_H
#define C1_GPT_OBOK_H

#include <stdint.h>

#include "c1_gpt.h"
#include "gpt_czytaj.h"

struct c1_gpt_tablica {
    uint32_t sektor;
    uint64_t sektory;
    struct c1_gpt_nagl g, z;       /* the main header (LBA 1) and the copy (where the main one says) */
    uint8_t glowny[4096], zapasowy[4096];
    uint32_t wpisy_dl;             /* n × size of an entry */
    uint8_t wpisy[C1_GPT_WPISY_MAKS_BAJTY]; /* both copies: the same bytes */
};

/* Reads the table of a disk of `sektory` sectors of `sektor` bytes. 0 read and consistent, 1 not a table C1 may change
 * (none, damaged, the copies differ), -1 an I/O error. */
int c1_gpt_tablica_czytaj(const struct c1_gpt_we *we, uint32_t sektor, uint64_t sektory, struct c1_gpt_tablica *t);

/* C1's place in the free space [od, koniec) (sectors; its start rounded up and its end down to a MiB): C1-EFI then
 * C1-DANE (u->efi_*, u->dane_*; u->sektor, u->sektory = the disk's). 0, or -1 (less than C1_OKNO_MIN_MIB). */
int c1_gpt_obok_uklad(uint32_t sektor, uint64_t sektory, uint64_t od, uint64_t koniec, struct c1_gpt_uklad *u);

/* The change in memory: the entries numbered usun[0], usun[1] (1-based; 0 — none) taken away — they must be C1's
 * (c1_gpt_wpis_c1) — then, with `nowe` (NULL: none), C1-EFI and C1-DANE put into the two lowest empty entries, their
 * GUIDs from `losowe` (32 bytes). New partitions only inside the usable range and over no other entry. Then the CRCs.
 * 0, or -1 (nothing changed in `t`). */
int c1_gpt_zmien(struct c1_gpt_tablica *t, const uint32_t usun[2], const struct c1_gpt_uklad *nowe, const uint8_t losowe[32]);

/* 0.16.0 (ADR 0081): the entry numbered `nr` (1-based) of a partition C1 takes whole, taken away in memory — only a
 * Microsoft basic data entry (c1_mapa_rodzaj_guid) that is not C1's and lies exactly over sectors [od, do_] (the map's
 * segment the window holds). c1_gpt_zmien then puts C1 into its place (and writes the CRCs). 0, or -1 (nothing changed). */
int c1_gpt_usun_obcy(struct c1_gpt_tablica *t, uint32_t nr, uint64_t od, uint64_t do_);

/* The numbers of C1's two entries (1-based) into usun[0] (C1-EFI) and usun[1] (C1-DANE), 0 for a missing one
 * (what is left of a C1, 0.28.0): 0, or -1 none or two of a kind. */
int c1_gpt_wpisy_c1(const struct c1_gpt_tablica *t, uint32_t usun[2]);

#endif
