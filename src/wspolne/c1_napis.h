/* C1 — a text from outside that C1 shows (0.32.0; before in c1_kom_strefa.c): the names of the sessions, of the elements
 * on the screen, the notifications of a zone. Pure; tested with them (test_komunikat, test_opis, test_powiad). */
#ifndef C1_NAPIS_H
#define C1_NAPIS_H

#include <stddef.h>
#include <stdint.h>

/* One code point of UTF-8 at s (n bytes left): its length, 0 when not valid (overlong, a surrogate, past U+10FFFF). */
size_t c1_napis_znak(const unsigned char *s, size_t n, uint32_t *k);
/* `dl` bytes of UTF-8 without control, invisible or direction-turning characters (names; 0.10.2: c1_opis.c). */
int c1_napis_dobry(const char *n, size_t dl);

#endif
