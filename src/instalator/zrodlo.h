/* C1 instalator — the stick checked before anything is written; the devices for c1_fat32 and start.c (zrodlo.c). */
#ifndef C1_INST_ZRODLO_H
#define C1_INST_ZRODLO_H

#include <stdint.h>

#include "c1_manifest.h"
#include "c1_uklad.h"

/* A device as c1_fat32 and start.c read and write it: `fd` from byte `od`. */
struct urzadzenie {
    int fd;
    uint64_t od;
};
int czytaj_urz(void *ctx, uint64_t od, void *buf, uint32_t n);
int pisz_urz(void *ctx, uint64_t od, const void *buf, uint32_t n);
int synchronizuj_urz(void *ctx);

/* What zbuduj-usb.sh signed (narzedzia/podpisz.c start): the source's manifest of the boot files and the places whose
 * content the digest leaves out (grubenv, slots A and B) — set by sprawdz_zrodlo. */
extern struct c1_manifest man_startu;
extern uint64_t bez[3];

/* The digest of the boot files of the C1-EFI at byte `od` of `fd` (`n` bytes): 0 when it is the manifest's. */
int pliki_startowe_zgodne(int fd, uint64_t od, uint64_t n);

/* The stick's slot A (layout `u`): its system and its boot files, both as the signed manifests of one release say;
 * *m = the slot's manifest. 0 or C1_INST_BLAD_*. */
int sprawdz_zrodlo(const struct c1_uklad *u, struct c1_manifest *m);

#endif
