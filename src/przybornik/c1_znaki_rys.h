/* C1 przybornik — the spare characters (c1_znaki.h) for c1_tekst.c: finding and drawing one. Not for programs, but for
 * c1_znaki_z_fd, which takes the file from ekran (c1_klient.c) or from nadzorca (ekran itself). */
#ifndef C1_ZNAKI_RYS_H
#define C1_ZNAKI_RYS_H

#include <stddef.h>
#include <stdint.h>

#include "c1_grafika.h"
#include "c1_znaki.h"

/* Whether `n` bytes at `p` are a file of spare characters whose tables lie inside it: 1 or 0. */
int c1_znaki_sprawdz(const uint8_t *p, size_t n);
/* From now on the text of this process uses this file (checked before; NULL: none). It stays in place. */
void c1_znaki_ustaw(const uint8_t *p, size_t n);
/* Maps the file `fd`, checks it and uses it; `fd` stays the caller's. 0, or -1 (then the text has '?' as before). */
int c1_znaki_z_fd(int fd);

/* Character `kod` for style `cz` at scale number `skala`: its own picture, or a pattern; NULL when there is none. */
const struct c1_znak *c1_znaki_szukaj(int skala, enum c1_cz cz, uint32_t kod);
/* Draws it with the pen at (x, y), a pattern `em` px high, in `kolor` (emoji in their own colours, as opaque as `kolor`). */
void c1_znaki_rysuj(struct c1_obraz *o, const struct c1_znak *z, int32_t x, int32_t y, float em, uint32_t kolor);

#endif
