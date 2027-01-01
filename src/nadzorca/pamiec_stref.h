/* C1 nadzorca — the memory of the zones (0.10.1, ADR 0044): how much a zone may get (step 2) and the rozdzielacz that
 * shares the computer's memory between C1 and the zones (step 3, T6). Pure (test_pamiec_stref). */
#ifndef C1_PAMIEC_STREF_H
#define C1_PAMIEC_STREF_H

#include <stdint.h>

#include "c1_uslugi.h"

/* What C1 keeps for itself, by the computer's memory (D3's recommendation; one table: pamiec_stref.c). */
uint32_t pamiec_rezerwa_c1(uint64_t ram_mib);

/* A zone's upper limit in MiB (D2, the owner 2026-11-16: the computer's memory minus C1's reserve), never below its
 * memory at the start (its row of C1_STREFY), whole 2 MiB, at most PAMIEC_STREFY_MAKS. */
#define PAMIEC_STREFY_MAKS 262144u /* = C1_STREFA_PAMIEC_MAKS (c1_komunikat.h) */
uint32_t pamiec_granica(uint64_t ram_mib, uint32_t start_mib);

/* One running zone as the rozdzielacz sees it (MiB). What the VMM said (STREFA_PAMIEC) is a hint, never the truth:
 * the twarda granica is the sandbox's memory.max (ADR 0044 T3, T4). */
struct pamiec_strefy {
    int fokus;              /* its window has the focus (gui: STREFA_FOKUS) */
    uint32_t granica, start; /* its upper limit, its memory at the start */
    int32_t w_c1;           /* the guest's memory C1 holds now */
    int32_t dostepna;       /* available in the guest by its own statistics; -1: not known yet */
    int32_t balon, cel;     /* in the balloon now; C1's target (the rozdzielacz changes it) */
    int32_t filmy;          /* what else it holds: its film decoder, its graphics broker, its VMM beyond w_c1 (the kernel's
                             * count) — no balloon gives them back, but they count when C1 chooses the zone to close */
};
#define PAMIEC_STREF_MAKS C1_STREFY_GRANICA /* zones at once */

/* How much more C1 gets back when the zone's balloon grows as far as it may: the memory C1 holds of the guest that the
 * guest does not need (its page cache), above its zapas of free memory; the focused one never below its memory at the
 * start (MiB); 0
 * while its statistics are not known. The free pages the guest already reported are C1's anyway. */
int32_t pamiec_moze_oddac(const struct pamiec_strefy *z);

/* Once a second: C1 has `dostepna_mib` free (and droppable), keeps `rezerwa_mib`. Below the reserve the balloons grow
 * (the zones in the background first, the one with the most to give first; the focused one last; a step a second at
 * most; never into a guest's zapas): the target makes the guest as big as what C1 should hold of it; with the reserve and
 * some more again they shrink (the focused one first). Returns PAMIEC_DOBRZE; PAMIEC_MALO
 * when C1 stays below its reserve and no balloon can take more (D3 (2): the window); PAMIEC_KRYTYCZNIE when it has also
 * less than a quarter of the reserve — *zamknij is then the zone in the background with the most memory (its guest and its
 * film decoder; D3 (3)), -1:
 * none (only the focused one: the kernel's OOM killer decides). */
enum { PAMIEC_DOBRZE = 0, PAMIEC_MALO = 1, PAMIEC_KRYTYCZNIE = 2 };
int pamiec_rozdziel(int64_t dostepna_mib, uint32_t rezerwa_mib, struct pamiec_strefy *s, int n, int *zamknij);

#endif
