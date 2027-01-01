/* C1 — what a C1-EFI partition holds, read from its device (0.7.1): one reader for zwiadowca (0.31.0:
 * it reads for nadzorca — the disk list, confirming a started slot) and the installer (which slot to write, which version runs). The format is in
 * c1_uklad.h (layout block, grubenv, slots) and c1_manifest.h (the slot manifests). A C1-EFI of C1 older than
 * 0.7.0 (no layout block) is not recognised (0.9.0: the manifest of C1 0.6.2–0.6.3 is no longer read). */
#ifndef C1_EFI_H
#define C1_EFI_H

#include <stdint.h>

#include "c1_manifest.h"
#include "c1_uklad.h"

struct c1_efi {
    int format;                 /* 2: A/B (0.7.0+); 0: nothing readable */
    struct c1_uklad uklad;      /* format 2 */
    struct c1_grubenv env;      /* format 2 (all 0 when grubenv is unreadable: env_ok = 0) */
    int env_ok;
    int dziala;                 /* format 2: the slot GRUB starts unless told otherwise (c1_slot: 0 = a, 1 = b) */
    struct c1_manifest slot[2]; /* format 2: each slot's manifest (wersja 0: the slot holds no system) */
};

/* Reads the partition behind `fd` (`rozmiar` bytes). 0 when it holds a layout block (format 2), -1 when not or
 * on an I/O error. */
int c1_efi_czytaj(int fd, uint64_t rozmiar, struct c1_efi *e);

/* 1: every field of `e` is what c1_efi_czytaj gives for a partition of `rozmiar` bytes with a layout block — nadzorca checks what
 * zwiadowca read for it (c1_zwiad.h). */
int c1_efi_dobre(const struct c1_efi *e, uint64_t rozmiar);

/* The manifest of what the partition runs: that of the slot GRUB starts (all zeros when there is none: wersja 0). */
const struct c1_manifest *c1_efi_dziala(const struct c1_efi *e);

#endif
