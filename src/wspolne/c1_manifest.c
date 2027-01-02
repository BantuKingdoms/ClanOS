/* C1 — the manifest of a system image. See c1_manifest.h. */
#include "c1_manifest.h"
#include "c1_bytes.h"
#include "c1_uklad.h"

#include <string.h>

#include "monocypher.h"

#define PODPIS_OFF 448u

int32_t c1_wersja_z_tekstu(const char *t)
{
    int32_t cz[3] = { 0, 0, 0 };
    int i = 0, cyfr = 0;
    for (; *t != '\0'; t++) {
        if (*t >= '0' && *t <= '9') {
            cz[i] = cz[i] * 10 + (*t - '0');
            if (++cyfr > 3 || cz[i] > 255)
                return -1;
        } else if (*t == '.' && cyfr > 0 && i < 2) {
            i++;
            cyfr = 0;
        } else {
            return -1;
        }
    }
    if (i != 2 || cyfr == 0)
        return -1;
    return cz[0] << 16 | cz[1] << 8 | cz[2];
}

void c1_klucz_id(const uint8_t klucz_publiczny[32], uint8_t id[8])
{
    crypto_blake2b(id, 8, klucz_publiczny, 32);
}

int c1_manifest_dobry(const struct c1_manifest *m)
{
    return (m->format == C1_MANIFEST_SLOT || m->format == C1_MANIFEST_START) && m->wersja <= 0xffffffu &&
           (m->flagi & ~C1_MANIFEST_PODPISANY) == 0 && m->fat_bajty != 0 &&
           m->fat_bajty <= (m->format == C1_MANIFEST_SLOT ? c1_slot_man_off(C1_SLOT_MAKS) : C1_MANIFEST_EFI_MAKS) &&
           m->tekst[sizeof m->tekst - 1] == '\0' && c1_wersja_z_tekstu(m->tekst) == (int32_t)m->wersja;
}

int c1_manifest_czytaj(const uint8_t *buf, struct c1_manifest *m)
{
    size_t i;
    memset(m, 0, sizeof *m);
    if (memcmp(buf, "K1M1", 4) != 0 || (c1_read32(buf + 4) != C1_MANIFEST_SLOT && c1_read32(buf + 4) != C1_MANIFEST_START))
        goto zle;
    m->format = c1_read32(buf + 4);
    m->wersja = c1_read32(buf + 8);
    m->flagi = c1_read32(buf + 12);
    m->fat_bajty = (uint64_t)c1_read32(buf + 16) | (uint64_t)c1_read32(buf + 20) << 32;
    memcpy(m->tekst, buf + 24, sizeof m->tekst);
    if (!c1_manifest_dobry(m))
        goto zle;
    memcpy(m->skrot, buf + 48, 32);
    memcpy(m->klucz_id, buf + 80, 8);
    memcpy(m->wydanie, buf + 88, sizeof m->wydanie);
    for (i = 88 + sizeof m->wydanie; i < PODPIS_OFF; i++)
        if (buf[i] != 0)
            goto zle;
    memcpy(m->podpis, buf + PODPIS_OFF, 64);
    return 0;
zle:
    memset(m, 0, sizeof *m);
    return -1;
}

void c1_manifest_zbuduj(struct c1_manifest *m, const uint8_t *klucz_tajny, const uint8_t *klucz_publiczny,
                        uint8_t *buf)
{
    memset(buf, 0, C1_MANIFEST_BAJTY);
    m->flagi = klucz_tajny != NULL ? C1_MANIFEST_PODPISANY : 0;
    if (klucz_tajny != NULL)
        c1_klucz_id(klucz_publiczny, m->klucz_id);
    else
        memset(m->klucz_id, 0, sizeof m->klucz_id);
    memcpy(buf, "K1M1", 4);
    c1_write32(buf + 4, m->format);
    c1_write32(buf + 8, m->wersja);
    c1_write32(buf + 12, m->flagi);
    c1_write32(buf + 16, (uint32_t)m->fat_bajty);
    c1_write32(buf + 20, (uint32_t)(m->fat_bajty >> 32));
    memcpy(buf + 24, m->tekst, sizeof m->tekst);
    buf[24 + sizeof m->tekst - 1] = '\0';
    memcpy(buf + 48, m->skrot, 32);
    memcpy(buf + 80, m->klucz_id, 8);
    memcpy(buf + 88, m->wydanie, sizeof m->wydanie);
    if (klucz_tajny != NULL) {
        crypto_eddsa_sign(buf + PODPIS_OFF, klucz_tajny, buf, PODPIS_OFF);
        memcpy(m->podpis, buf + PODPIS_OFF, 64);
    } else {
        memset(m->podpis, 0, sizeof m->podpis);
    }
}

int c1_manifest_sprawdz_podpis(const uint8_t *buf, const uint8_t klucz_publiczny[32])
{
    struct c1_manifest m;
    uint8_t id[8];
    if (c1_manifest_czytaj(buf, &m) != 0 || !(m.flagi & C1_MANIFEST_PODPISANY))
        return -1;
    c1_klucz_id(klucz_publiczny, id);
    if (memcmp(id, m.klucz_id, 8) != 0) /* public data: no constant-time compare needed */
        return -1;
    return crypto_eddsa_check(buf + PODPIS_OFF, klucz_publiczny, buf, PODPIS_OFF) == 0 ? 0 : -1;
}
