/* C1 — the UEFI boot entry "Clan C1" (0.14.8 step 1, ADR 0072): a load option Boot#### (UEFI 2.10, 3.1.3) whose device
 * path is the C1-EFI partition by its GUID (HD node) and the file \EFI\BOOT\BOOTX64.EFI (shim) on it; and the edits of
 * BootOrder. Pure: nadzorca (efi_wpis.c) reads and writes the variables through efivarfs, this builds and reads their
 * bytes (without efivarfs's 4 bytes of attributes). Host test: test_efi_wpis (efibootmgr reads what it builds), fuzzing:
 * fuzz_efi_wpis. */
#ifndef C1_EFI_WPIS_H
#define C1_EFI_WPIS_H

#include <stddef.h>
#include <stdint.h>

#define C1_EFI_OPIS "Clan C1"
#define C1_EFI_PLIK "\\EFI\\BOOT\\BOOTX64.EFI"
#define C1_EFI_WPIS_MAKS 512   /* bytes of a load option C1 builds or reads (longer: not ours) */
#define C1_EFI_KOLEJNOSC_MAKS 256 /* entries of BootOrder C1 keeps (more: C1 leaves the order as it is) */
#define C1_EFI_AKTYWNY 0x1u   /* LOAD_OPTION_ACTIVE */

struct c1_efi_hd { /* a partition of a GPT disk as the HD node names it; od, dl — in the disk's logical blocks */
    uint32_t nr;
    uint64_t od, dl;
    uint8_t guid[16]; /* the unique partition GUID, as on the disk */
};

struct c1_efi_wpis {
    uint32_t atrybuty;
    char opis[64];   /* the description: ASCII, anything else '?' */
    int hd;          /* 1: the device path has a GPT HD node (the first one; short or full path) — `partycja` */
    struct c1_efi_hd partycja;
    int usb;         /* 1: a USB one — a USB node in its path, or its description says so (firmware with its own paths) */
};

/* The entry "Clan C1" for partition `p`: its length in `b`, 0 when `maks` is too small. */
size_t c1_efi_wpis_zbuduj(uint8_t *b, size_t maks, const struct c1_efi_hd *p);
/* A load option: 0 and `w` filled when it is well formed (the checks of the kernel's validate_load_option and more:
 * every node within its path, the path ends with End Entire); -1 otherwise. */
int c1_efi_wpis_czytaj(const uint8_t *b, size_t n, struct c1_efi_wpis *w);
/* 1: `w` is C1's entry for the partition with GUID `guid` (description "Clan C1", HD node with that GUID). */
int c1_efi_wpis_nasz(const struct c1_efi_wpis *w, const uint8_t guid[16]);

/* A GUID as the kernel writes it (PARTUUID, "c12a7328-f81f-11d2-ba4b-00a0c93ec93b", any case) → the bytes on a disk.
 * 0, or -1 when it is not one. */
int c1_efi_guid(const char *s, uint8_t g[16]);
/* The number of an efivarfs file "Boot####-8be4df61-93ca-11d2-aa0d-00e098032b8c" (#### — four hex digits): 0..0xFFFF,
 * -1 for any other name (BootOrder, BootCurrent, Boot#### of another vendor's GUID…). */
int c1_efi_numer(const char *plik);

/* BootOrder `k` (n entries, room for `maks`) with entry `nr`: na_poczatek = 1 — first, once (after an install);
 * 0 — left where it is, or added at the end when missing (restored at a start: the owner's order stays). Returns the new
 * count, or -1 when there is no room. */
int c1_efi_kolejnosc(uint16_t *k, int n, int maks, uint16_t nr, int na_poczatek);
/* BootOrder `k` (n entries) without entry `nr` (0.14.8 step 2: C1 taken away from a disk). Returns the new count. */
int c1_efi_kolejnosc_bez(uint16_t *k, int n, uint16_t nr);

#endif
