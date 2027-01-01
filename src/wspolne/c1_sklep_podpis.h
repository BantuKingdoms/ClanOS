/* C1 — the signature of the Sklep's catalog (0.14.0 step 2a): the build's tool signs, the writing program checks, and
 * nadzorca once more before it reads the catalog (0.31.0, ADR 0122). The format: c1_sklep.h. */
#ifndef C1_SKLEP_PODPIS_H
#define C1_SKLEP_PODPIS_H

#include <stddef.h>
#include <stdint.h>

#include "c1_sklep.h"

/* The 64 bytes after the signed part (`dl` bytes, c1_sklep_zbuduj): the signature, or zeros without a key (a developer
 * build; s->klucz_id must be the key's id — or zeros — before building). */
void c1_sklep_podpisz(uint8_t *b, size_t dl, const uint8_t klucz_tajny[64]);

/* 0: `n` bytes are a catalog signed by `klucz_publiczny`; -1 otherwise. The signature is checked before the content is read. */
int c1_sklep_sprawdz_podpis(const uint8_t *b, size_t n, const uint8_t klucz_publiczny[32]);

#endif
