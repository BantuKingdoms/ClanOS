/* C1 — what zwiadowca answers nadzorca (0.31.0, ADR 0122). Nadzorca is root, so it does not read data C1 did not make: a C1-EFI
 * of a stick somebody put in, a partition table, the firmware's boot entries another system wrote. It asks zwiadowca — a
 * process in its own cage, started for one question — through one memfd: the question goes in, the answer over it. Both are fixed
 * structures of the same build; nadzorca checks every field of the answer (the functions *_dobra below) before it uses any. */
#ifndef C1_ZWIAD_H
#define C1_ZWIAD_H

#include <stddef.h>
#include <stdint.h>

#include "c1_efi.h"
#include "c1_efi_wpis.h"
#include "c1_gpt.h"

#define C1_ZWIAD_ZNAK 0x5a57314bu /* "C1WZ" */
#define C1_ZWIAD_PYTANIE INT32_MIN /* wynik of a question: nobody has answered yet */
enum c1_zwiad_tryb {
    C1_ZWIAD_EFI = 1,     /* the C1-EFI partition on fd 4 → struct c1_zwiad_efi */
    C1_ZWIAD_TABLICA = 2, /* the partition table of the disk on fd 4 with C1-DANE to its end → struct c1_zwiad_tablica */
    C1_ZWIAD_WPISY = 3,   /* boot entries (their bytes in the question) → struct c1_zwiad_wpisy */
};

/* The head of a question; the answer repeats it with its `wynik`. */
struct c1_zwiad_nagl {
    uint32_t znak, tryb;
    int32_t wynik;    /* the answer: 0 done, 1 (TABLICA) nothing to gain, -1 not what C1 looks for */
    uint32_t n;       /* WPISY: entries 1..C1_ZWIAD_WPISOW; others 0 */
    uint32_t sektor;  /* TABLICA: 512 or 4096; others 0 */
    uint32_t zero;
    uint64_t rozmiar; /* EFI: the partition's bytes; TABLICA: the disk's sectors; WPISY: 0 */
    uint64_t od;      /* TABLICA: the first sector of C1-DANE; others 0 */
};

struct c1_zwiad_efi {
    struct c1_zwiad_nagl g;
    struct c1_efi e;
};

struct c1_zwiad_tablica {
    struct c1_zwiad_nagl g;
    uint64_t koniec; /* the new last sector of C1-DANE */
    uint64_t stary_zapasowy; /* where the old table had its backup copy (any number: the caller checks it against the disk) */
    uint8_t mbr[4096], glowny[4096], zapasowy[4096], wpisy[C1_GPT_WPISY_BAJTY];
};

#define C1_ZWIAD_WPISOW 64
struct c1_zwiad_wpisy_pytanie {
    struct c1_zwiad_nagl g;
    struct {
        uint32_t dl; /* 1..C1_EFI_WPIS_MAKS */
        uint8_t b[C1_EFI_WPIS_MAKS];
    } w[C1_ZWIAD_WPISOW];
};
struct c1_zwiad_wpisy {
    struct c1_zwiad_nagl g;
    struct {
        int32_t dobry; /* 1: a well formed entry, in `w`; 0: not (then `w` is zeros) */
        struct c1_efi_wpis w;
    } w[C1_ZWIAD_WPISOW];
};

/* The answer to question `p`, every field in its range: 1, or 0 (then nadzorca takes none of it). `o` need not be answered. */
int c1_zwiad_efi_dobra(const struct c1_zwiad_efi *o, const struct c1_zwiad_nagl *p);
int c1_zwiad_tablica_dobra(const struct c1_zwiad_tablica *o, const struct c1_zwiad_nagl *p);
int c1_zwiad_wpisy_dobra(const struct c1_zwiad_wpisy *o, const struct c1_zwiad_nagl *p);

#endif
