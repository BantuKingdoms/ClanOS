/* C1 — the English texts as the build makes them (scripts/locales.py → build/gen/c1_jezyk_dane.c): the hashes of the Polish
 * texts in order, each with the place of its English one in one block of NUL-ended texts. Read only by c1_jezyk.c. */
#ifndef C1_JEZYK_DANE_H
#define C1_JEZYK_DANE_H

#include <stdint.h>

struct c1_tekst_en {
    uint32_t skrot; /* FNV-1a of the Polish text's bytes (with a context: context, byte 4, text) */
    uint32_t gdzie; /* its English text in c1_angielski_teksty */
};
extern const uint32_t c1_angielski_n;
extern const struct c1_tekst_en c1_angielski[];
extern const char c1_angielski_teksty[];

#endif
