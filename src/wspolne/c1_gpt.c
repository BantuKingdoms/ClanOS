/* C1 — GPT for the installed disk (shared by instalator and nadzorca). See c1_gpt.h. */
#include "c1_gpt.h"

#include <string.h>

#include "c1_bytes.h"

/* Partition type GUIDs as stored on disk (the first three fields little-endian). */
static const uint8_t TYP_EFI[16] = { 0x28, 0x73, 0x2a, 0xc1, 0x1f, 0xf8, 0xd2, 0x11,
                                     0xba, 0x4b, 0x00, 0xa0, 0xc9, 0x3e, 0xc9, 0x3b }; /* C12A7328-F81F-11D2-BA4B-00A0C93EC93B */
static const uint8_t TYP_LINUX[16] = { 0xaf, 0x3d, 0xc6, 0x0f, 0x83, 0x84, 0x72, 0x47,
                                       0x8e, 0x79, 0x3d, 0x69, 0xd8, 0x47, 0x7d, 0xe4 }; /* 0FC63DAF-8483-4772-8E79-3D69D8477DE4 */

uint32_t c1_crc32(const void *dane, size_t n)
{
    const uint8_t *p = dane;
    uint32_t c = 0xffffffffu;
    size_t i;
    int k;
    for (i = 0; i < n; i++) {
        c ^= p[i];
        for (k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1u)));
    }
    return ~c;
}

int c1_gpt_uklad(uint64_t bajty, uint32_t sektor, struct c1_gpt_uklad *u)
{
    uint64_t mib, koniec;
    memset(u, 0, sizeof *u);
    if (sektor != 512 && sektor != 4096)
        return -1;
    mib = C1_GPT_MIB / sektor;
    u->sektor = sektor;
    u->sektory = bajty / sektor;
    u->wpisy_sektory = C1_GPT_WPISY_BAJTY / sektor;
    if (u->sektory < (uint64_t)(2 + C1_GPT_EFI_MIB + C1_GPT_DANE_MIN_MIB) * mib)
        return -1;
    u->pierwszy = 2 + u->wpisy_sektory;
    u->ostatni = u->sektory - 2 - u->wpisy_sektory;
    u->efi_od = mib;
    u->efi_do = u->efi_od + (uint64_t)C1_GPT_EFI_MIB * mib - 1;
    u->dane_od = u->efi_do + 1;
    koniec = (u->ostatni + 1) / mib * mib; /* the data partition ends on a MiB boundary */
    if (koniec <= u->dane_od || koniec - u->dane_od < (uint64_t)C1_GPT_DANE_MIN_MIB * mib)
        return -1;
    u->dane_do = koniec - 1;
    return 0;
}

/* A random GUID (version 4, RFC 4122 variant) in the on-disk byte order. */
static void guid(uint8_t *g, const uint8_t *losowe)
{
    memcpy(g, losowe, 16);
    g[7] = (uint8_t)((g[7] & 0x0f) | 0x40);
    g[8] = (uint8_t)((g[8] & 0x3f) | 0x80);
}

static void wpis(uint8_t *w, const uint8_t *typ, const uint8_t *losowe, uint64_t od, uint64_t do_, const char *nazwa)
{
    size_t i;
    memset(w, 0, C1_GPT_WPIS);
    memcpy(w, typ, 16);
    guid(w + 16, losowe);
    c1_write64(w + 32, od);
    c1_write64(w + 40, do_);
    for (i = 0; nazwa[i] != '\0' && i < 36; i++)
        c1_write16(w + 56 + 2 * i, (uint16_t)(unsigned char)nazwa[i]);
}

static void naglowek(uint8_t *n, const struct c1_gpt_uklad *u, const uint8_t *dysk, uint64_t moj, uint64_t drugi,
                     uint64_t wpisy_lba, uint32_t crc_wpisow)
{
    memset(n, 0, u->sektor);
    memcpy(n, "EFI PART", 8);
    c1_write32(n + 8, 0x00010000u);
    c1_write32(n + 12, 92);
    c1_write64(n + 24, moj);
    c1_write64(n + 32, drugi);
    c1_write64(n + 40, u->pierwszy);
    c1_write64(n + 48, u->ostatni);
    memcpy(n + 56, dysk, 16);
    c1_write64(n + 72, wpisy_lba);
    c1_write32(n + 80, C1_GPT_WPISY);
    c1_write32(n + 84, C1_GPT_WPIS);
    c1_write32(n + 88, crc_wpisow);
    c1_write32(n + 16, c1_crc32(n, 92));
}

void c1_gpt_wpis(uint8_t *w, int dane, const uint8_t losowe[16], uint64_t od, uint64_t do_)
{
    wpis(w, dane ? TYP_LINUX : TYP_EFI, losowe, od, do_, dane ? "C1-DANE" : "C1-EFI");
}

int c1_gpt_wpis_c1(const uint8_t *w)
{
    static const char *const nazwy[2] = { "C1-EFI", "C1-DANE" };
    for (int r = 0; r < 2; r++) {
        size_t k, l = strlen(nazwy[r]);
        if (memcmp(w, r ? TYP_LINUX : TYP_EFI, 16) != 0)
            continue;
        for (k = 0; k <= l; k++) /* with the 0 after the name */
            if (c1_read16(w + 56 + 2 * k) != (uint16_t)(k < l ? (unsigned char)nazwy[r][k] : 0))
                break;
        if (k > l)
            return r + 1;
    }
    return 0;
}

void c1_gpt_zbuduj(const struct c1_gpt_uklad *u, const uint8_t losowe[48], uint8_t *mbr, uint8_t *glowny,
                   uint8_t *zapasowy, uint8_t *wpisy)
{
    uint8_t dysk[16];
    uint64_t rozmiar = u->sektory - 1;
    uint32_t crc;

    memset(wpisy, 0, C1_GPT_WPISY_BAJTY);
    wpis(wpisy, TYP_EFI, losowe + 16, u->efi_od, u->efi_do, "C1-EFI");
    wpis(wpisy + C1_GPT_WPIS, TYP_LINUX, losowe + 32, u->dane_od, u->dane_do, "C1-DANE");
    crc = c1_crc32(wpisy, C1_GPT_WPISY_BAJTY);
    guid(dysk, losowe);
    naglowek(glowny, u, dysk, 1, u->sektory - 1, 2, crc);
    naglowek(zapasowy, u, dysk, u->sektory - 1, 1, u->sektory - 1 - u->wpisy_sektory, crc);

    /* protective MBR: one partition of type 0xEE over the whole disk (at most 2^32-1 sectors) */
    memset(mbr, 0, u->sektor);
    mbr[446 + 1] = 0x00;
    mbr[446 + 2] = 0x02;
    mbr[446 + 4] = 0xee;
    mbr[446 + 5] = 0xff;
    mbr[446 + 6] = 0xff;
    mbr[446 + 7] = 0xff;
    c1_write32(mbr + 446 + 8, 1);
    c1_write32(mbr + 446 + 12, rozmiar > 0xffffffffu ? 0xffffffffu : (uint32_t)rozmiar);
    mbr[510] = 0x55;
    mbr[511] = 0xaa;
}

/* ---- C1-DANE to the end of a USB stick (0.8.0 step 5, ADR 0033) ---- */

static int naglowek_dobry(const uint8_t *n, uint32_t sektor, uint64_t sektory)
{
    uint8_t kopia[92];
    if (memcmp(n, "EFI PART", 8) != 0 || c1_read32(n + 8) != 0x00010000u || c1_read32(n + 12) != 92 || c1_read64(n + 24) != 1 ||
        c1_read64(n + 72) != 2 || c1_read32(n + 80) != C1_GPT_WPISY || c1_read32(n + 84) != C1_GPT_WPIS ||
        c1_read64(n + 40) < 2 + C1_GPT_WPISY_BAJTY / sektor || c1_read64(n + 48) < c1_read64(n + 40) || c1_read64(n + 48) >= sektory)
        return 0;
    memcpy(kopia, n, sizeof kopia);
    memset(kopia + 16, 0, 4);
    return c1_crc32(kopia, sizeof kopia) == c1_read32(n + 16);
}

/* The entry of C1-DANE starting at `od` (UTF-16LE name, nothing after it), or -1. */
static int wpis_danych(const uint8_t *wpisy, uint64_t od)
{
    static const char nazwa[] = "C1-DANE";
    for (int i = 0; i < (int)C1_GPT_WPISY; i++) {
        const uint8_t *w = wpisy + (size_t)i * C1_GPT_WPIS;
        size_t k;
        if (c1_read64(w + 32) != od)
            continue;
        for (k = 0; k < sizeof nazwa; k++) /* with the 0 after the name */
            if (c1_read16(w + 56 + 2 * k) != (uint16_t)(unsigned char)nazwa[k])
                break;
        if (k == sizeof nazwa)
            return i;
    }
    return -1;
}

int c1_gpt_powieksz(uint32_t sektor, uint64_t sektory, uint64_t dane_od, uint8_t *mbr, uint8_t *glowny, uint8_t *zapasowy,
                    uint8_t *wpisy, uint64_t *nowy_koniec)
{
    struct c1_gpt_uklad u;
    uint64_t mib, koniec, stary;
    uint8_t dysk[16];
    int d;
    if ((sektor != 512 && sektor != 4096) || !naglowek_dobry(glowny, sektor, sektory) ||
        c1_read32(glowny + 88) != c1_crc32(wpisy, C1_GPT_WPISY_BAJTY) || (d = wpis_danych(wpisy, dane_od)) < 0)
        return -1;
    stary = c1_read64(wpisy + (size_t)d * C1_GPT_WPIS + 40);
    for (int i = 0; i < (int)C1_GPT_WPISY; i++) /* nothing after C1-DANE (it is the last partition) */
        if (i != d && c1_read64(wpisy + (size_t)i * C1_GPT_WPIS + 32) > stary)
            return -1;
    memset(&u, 0, sizeof u);
    mib = C1_GPT_MIB / sektor;
    u.sektor = sektor;
    u.sektory = sektory;
    u.wpisy_sektory = C1_GPT_WPISY_BAJTY / sektor;
    u.pierwszy = c1_read64(glowny + 40);
    u.ostatni = sektory - 2 - u.wpisy_sektory;
    koniec = (u.ostatni + 1) / mib * mib - 1; /* on a MiB boundary, as the installer does */
    if (stary < dane_od || stary > c1_read64(glowny + 48) || koniec <= stary || koniec - stary < 16 * mib)
        return 1;
    c1_write64(wpisy + (size_t)d * C1_GPT_WPIS + 40, koniec);
    memcpy(dysk, glowny + 56, 16);
    naglowek(glowny, &u, dysk, 1, sektory - 1, 2, c1_crc32(wpisy, C1_GPT_WPISY_BAJTY));
    naglowek(zapasowy, &u, dysk, sektory - 1, 1, sektory - 1 - u.wpisy_sektory, c1_crc32(wpisy, C1_GPT_WPISY_BAJTY));
    if (mbr[446 + 4] == 0xee) /* the protective MBR covers the whole disk again (at most 2^32-1 sectors) */
        c1_write32(mbr + 446 + 12, sektory - 1 > 0xffffffffu ? 0xffffffffu : (uint32_t)(sektory - 1));
    *nowy_koniec = koniec;
    return 0;
}

uint64_t c1_gpt_drugi(const uint8_t *naglowek)
{
    return c1_read64(naglowek + 32);
}
