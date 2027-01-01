/* C1 — the C1-EFI partition, format 2: two system slots (A/B) and GRUB's state (ADR 0022).
 *
 * A FAT32 file system (the EFI system partition) holding shim, GRUB, grub.cfg and three files that never
 * move once the image is built (contiguous clusters):
 *   /boot/grub/grubenv  GRUB's environment block (1024 B): which slot runs, which one to try once
 *   /c1/a.img, /c1/b.img  the slots, of the same size: an inner FAT image with /c1.efi (the whole system, signed) and
 *                       since 0.10.9 the browser's zone image after it (c1_obraz_strefy.h); in the slot's last MiB its
 *                       slot manifest (c1_slot_man_off: c1_manifest.h, format 2) and the manifest of the boot files of
 *                       its release right after it (c1_slot_start_off: format 3, 0.9.0)
 * Where they are is written in the layout block at C1_UKLAD_OFF (in the FAT32 reserved sectors, which
 * no FAT driver uses), 512 bytes, little-endian:
 *    0 "K1U1"   4 format 1   8 FAT bytes   16 grubenv offset   24 slot bytes   32 slot A offset
 *   40 slot B offset   48 .. 495 zeros   496 BLAKE2b-128 of bytes 0..495 (damage, not attacks)
 * The slot size: 128 MiB up to 0.10.9 step 4; C1_SLOT_NOWY (768 MiB) since step 4b (ADR 0050, the owner's D10) on new
 * sticks and installs — any whole number of MiB from C1_SLOT_MIN to C1_SLOT_MAKS is read, so an older disk is still
 * recognised (an update needs the same layout on both sides: the installer refuses otherwise).
 * nadzorca (confirming a new slot) writes only grubenv; the installer (update) a slot and grubenv, and since 0.9.0
 * the boot files beside the old ones, switched over in one write (src/instalator/start.c, ADR 0038).
 *
 * GRUB's environment block: "# GRUB Environment Block\n", lines "name=value\n", '#' up to 1024 bytes.
 * Our variables: c1_slot (the confirmed slot), c1_nowy (to try once on the next start), c1_start (what
 * GRUB started this time), c1_proba (the slot of the last try, until C1 confirms or reports it). Values
 * "a", "b" or empty. Pure functions (host test + fuzzing). */
#ifndef C1_UKLAD_H
#define C1_UKLAD_H

#include <stdint.h>

#define C1_UKLAD_OFF 1024u
#define C1_UKLAD_BAJTY 512u
#define C1_GRUBENV_BAJTY 1024u
#define C1_SLOT_MIN (128ull << 20)
#define C1_SLOT_MAKS (2048ull << 20)
#define C1_SLOT_NOWY (768ull << 20) /* the slots of the sticks and installs since 0.10.9 step 4b */
#define C1_SLOT_MIB (1ull << 20)

/* In a slot of `slot_bajty`: its manifest in the last MiB, the manifest of the boot files right after it. */
static inline uint64_t c1_slot_man_off(uint64_t slot_bajty) { return slot_bajty - C1_SLOT_MIB; }
static inline uint64_t c1_slot_start_off(uint64_t slot_bajty) { return slot_bajty - C1_SLOT_MIB + 512u; }

struct c1_uklad {
    uint64_t fat_bajty;
    uint64_t grubenv_off;
    uint64_t slot_bajty;
    uint64_t slot_off[2]; /* [0] = a, [1] = b */
};

/* Parses and checks the block against a partition of `partycja` bytes: everything inside the FAT,
 * sector (512 B) aligned, beyond the first 64 KiB, the slots a whole number of MiB from C1_SLOT_MIN to C1_SLOT_MAKS and
 * nothing overlapping. 0 or -1. */
int c1_uklad_czytaj(const uint8_t *buf, uint64_t partycja, struct c1_uklad *u);
/* The same rules for a block already parsed: 1 or 0. */
int c1_uklad_dobry(const struct c1_uklad *u, uint64_t partycja);
void c1_uklad_zbuduj(const struct c1_uklad *u, uint8_t *buf);

struct c1_grubenv {
    char slot, nowy, start, proba; /* 'a', 'b' or 0 */
    /* 0.13.0 step 3 (ADR 0058): written by GRUB, read by nadzorca */
    char licznik; /* starts of the confirmed slot since its last confirmation: '1', '2' (then the rescue mode) or 0 */
    char tryb;    /* 'r': GRUB started this C1 in the rescue mode (the menu, or two starts without confirmation); or 0 */
    /* 0.28.0 (ADR 0100): what the password and rescue screens show before the vault opens; an older C1 ignores both */
    char jezyk; /* 'p' Polish, 'a' English (c1_jezyk.h); or 0: never chosen */
    char motyw; /* 'j' light, 'c' dark; or 0 */
};

/* Parses 1024 bytes. Other variables are allowed but ignored; ours (C1_GRUBENV_ZMIENNE: the name and the letters it may
 * hold) must be empty or one of their letters. 0 or -1. Missing variables are 0. */
int c1_grubenv_czytaj(const uint8_t *buf, struct c1_grubenv *e);
/* 1: every variable of `e` is 0 or one of its letters. */
int c1_grubenv_dobry(const struct c1_grubenv *e);
/* The same bytes GRUB's save_env writes for these values (variables in this order). */
void c1_grubenv_zbuduj(const struct c1_grubenv *e, uint8_t *buf);

/* Slot letter → index: 'a' → 0, 'b' → 1, else -1. */
int c1_slot_nr(char slot);

/* What nadzorca does after a successful start (C1_AB_*), from the grubenv of the installed disk and
 * whether the slot GRUB started there holds the very build that runs now (`ten_sam`). */
enum c1_ab {
    C1_AB_NIC = 0,       /* nothing pending */
    C1_AB_POTWIERDZ = 1, /* the slot tried once started: make it the confirmed one */
    C1_AB_NIEUDANA = 2,  /* the slot tried once did not start: GRUB went back; tell the owner */
};
enum c1_ab c1_ab_decyzja(const struct c1_grubenv *e, int ten_sam);

#endif
