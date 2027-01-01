/* C1 — the signature of the Sklep's catalog (c1_sklep.h): EdDSA with the key of the releases (Monocypher), signed by the
 * build's tool, checked by the writing program. Apart from the parser, so that the Sklep window reads the catalog
 * without the cryptography. */
#include "c1_sklep_podpis.h"
#include "c1_manifest.h"

#include <string.h>

#include "monocypher.h"

void c1_sklep_podpisz(uint8_t *b, size_t dl, const uint8_t klucz_tajny[64])
{
    if (klucz_tajny != NULL)
        crypto_eddsa_sign(b + dl, klucz_tajny, b, dl);
    else
        memset(b + dl, 0, 64);
}

int c1_sklep_sprawdz_podpis(const uint8_t *b, size_t n, const uint8_t klucz_publiczny[32])
{
    struct c1_sklep s;
    uint8_t id[8];
    /* 0.31.0 (ADR 0122): the signature first — nothing of the content is read before the key says it is C1's */
    if (n < C1_SKLEP_NAGLOWEK + 64 || n > C1_SKLEP_BAJTY_MAKS ||
        crypto_eddsa_check(b + n - 64, klucz_publiczny, b, n - 64) != 0 || c1_sklep_czytaj(b, n, &s) != 0)
        return -1;
    c1_klucz_id(klucz_publiczny, id);
    if (memcmp(id, s.klucz_id, 8) != 0) /* public data: no constant-time compare needed */
        return -1;
    return s.dl == n - 64 ? 0 : -1;
}
