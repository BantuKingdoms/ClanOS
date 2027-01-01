/* Host tests of reading a whole C1-EFI partition (c1_efi.h, 0.7.1) from a sparse file: format 2 with the
 * running slot taken from grubenv, an unreadable grubenv (slot a, env_ok 0), a disk of C1 0.6.2–0.6.3
 * (no longer recognised since 0.9.0), and nothing recognisable. What nadzorca and the installer decide from it is tested in QEMU. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "c1_efi.h"
#include "c1_io.h"
#include "c1_test_host.h"
#include "monocypher.h"

#define SLOT (128ull << 20) /* the slots of these images: the size up to 0.10.9 step 4 (still read) */

#define MIB (1ull << 20)
#define PARTYCJA (300 * MIB)

static void manifest(int fd, uint64_t off, uint32_t format, uint32_t wersja, int podpisany)
{
    uint8_t b[C1_MANIFEST_BAJTY], ziarno[32] = { 1 }, tajny[64], pub[32];
    struct c1_manifest m;
    memset(&m, 0, sizeof m);
    m.format = format;
    m.wersja = wersja;
    m.fat_bajty = c1_slot_man_off(SLOT);
    c1_wersja_tekst(wersja, m.tekst, sizeof m.tekst);
    m.wydanie[0] = (uint8_t)wersja;
    if (podpisany)
        crypto_eddsa_key_pair(tajny, pub, ziarno);
    c1_manifest_zbuduj(&m, podpisany ? tajny : NULL, podpisany ? pub : NULL, b);
    if (c1_pisz_calosc(fd, b, sizeof b, off) != 0)
        abort();
}

static void grubenv(int fd, uint64_t off, const char *tekst)
{
    uint8_t b[C1_GRUBENV_BAJTY];
    memset(b, '#', sizeof b);
    memcpy(b, tekst, strlen(tekst));
    if (c1_pisz_calosc(fd, b, sizeof b, off) != 0)
        abort();
}

static int nowy_plik(char *sciezka)
{
    int fd = mkstemp(sciezka);
    if (fd < 0 || ftruncate(fd, (off_t)PARTYCJA) != 0)
        abort();
    unlink(sciezka);
    return fd;
}

int main(void)
{
    struct c1_uklad u = { 280 * MIB, 1 * MIB, SLOT, { 4 * MIB, 132 * MIB } };
    uint8_t b[C1_UKLAD_BAJTY];
    struct c1_efi e;
    char sciezka[] = "/tmp/c1-test-efi-XXXXXX", w[16];
    int fd = nowy_plik(sciezka);

    c1_wersja_tekst(0x010aff, w, sizeof w);
    EXPECT(strcmp(w, "1.10.255") == 0);

    /* nothing written: not C1 */
    EXPECT(c1_efi_czytaj(fd, PARTYCJA, &e) == -1 && e.format == 0 && c1_efi_dziala(&e)->wersja == 0);

    /* 0.6.2–0.6.3: only a manifest (format 1) at 47 MiB — not recognised since 0.9.0 */
    manifest(fd, 47 * MIB, 1, 0x000603, 1);
    EXPECT(c1_efi_czytaj(fd, PARTYCJA, &e) == -1 && e.format == 0 && c1_efi_dziala(&e)->wersja == 0);

    /* format 2: layout block, grubenv, slot a 0.7.0 (unsigned), slot b 0.7.1 (signed) */
    c1_uklad_zbuduj(&u, b);
    if (c1_pisz_calosc(fd, b, sizeof b, C1_UKLAD_OFF) != 0)
        abort();
    manifest(fd, u.slot_off[0] + c1_slot_man_off(SLOT), 2, 0x000700, 0);
    manifest(fd, u.slot_off[1] + c1_slot_man_off(SLOT), 2, 0x000701, 1);
    grubenv(fd, u.grubenv_off, "# GRUB Environment Block\nc1_slot=b\nc1_nowy=\nc1_start=b\nc1_proba=\n");
    EXPECT(c1_efi_czytaj(fd, PARTYCJA, &e) == 0 && e.format == 2 && e.env_ok && e.env.slot == 'b' && e.dziala == 1);
    EXPECT(e.uklad.slot_off[1] == 132 * MIB && e.slot[0].wersja == 0x000700 && e.slot[1].wersja == 0x000701 &&
           e.slot[1].wydanie[0] == 0x01);
    EXPECT(c1_efi_dziala(&e) == &e.slot[1] && (e.slot[1].flagi & C1_MANIFEST_PODPISANY) &&
           !(e.slot[0].flagi & C1_MANIFEST_PODPISANY));

    /* an empty c1_slot is slot a (as in GRUB) */
    grubenv(fd, u.grubenv_off, "# GRUB Environment Block\nc1_slot=\n");
    EXPECT(c1_efi_czytaj(fd, PARTYCJA, &e) == 0 && e.env_ok && e.dziala == 0 && c1_efi_dziala(&e)->wersja == 0x000700);

    /* grubenv damaged: still format 2, env_ok 0, slot a */
    grubenv(fd, u.grubenv_off, "zepsute\n");
    EXPECT(c1_efi_czytaj(fd, PARTYCJA, &e) == 0 && e.format == 2 && !e.env_ok && e.dziala == 0 && e.env.slot == 0);
    /* ...and what runs there is slot A's version (0.7.1, confirmed in 0.7.2): the disk list in nadzorca shows
     * it, and the installer compares the stick with it before writing the whole partition — no going back */
    EXPECT(c1_efi_dziala(&e) == &e.slot[0] && c1_efi_dziala(&e)->wersja == 0x000700);

    /* a slot without a manifest (never written) reads as version 0 */
    {
        uint8_t zera[C1_MANIFEST_BAJTY] = { 0 };
        if (c1_pisz_calosc(fd, zera, sizeof zera, u.slot_off[1] + c1_slot_man_off(SLOT)) != 0)
            abort();
    }
    EXPECT(c1_efi_czytaj(fd, PARTYCJA, &e) == 0 && e.slot[1].wersja == 0 && e.slot[0].wersja == 0x000700);

    /* a manifest of the boot files (format 3) in place of a slot manifest is not one */
    manifest(fd, u.slot_off[1] + c1_slot_man_off(SLOT), C1_MANIFEST_START, 0x000701, 0);
    EXPECT(c1_efi_czytaj(fd, PARTYCJA, &e) == 0 && e.slot[1].wersja == 0);

    /* the whole-buffer reader: past the end is an error (EIO), not a short read */
    EXPECT(c1_czytaj_calosc(fd, b, sizeof b, PARTYCJA - 10) == -1);

    close(fd);
    return C1_TEST_KONIEC("test_efi");
}
