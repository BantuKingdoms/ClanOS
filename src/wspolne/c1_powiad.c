/* C1 — the text of a notification from a zone (0.32.0, ADR 0128): see c1_powiad.h. */
#include "c1_powiad.h"

#include <string.h>

#include "c1_napis.h"

#define WIELOKROPEK "\xe2\x80\xa6"

static int dobry(const char *t, size_t n)
{
    return n == 0 || (t[0] != ' ' && t[n - 1] != ' ' && c1_napis_dobry(t, n));
}

int c1_powiad_czytaj(const uint8_t *b, size_t n, struct c1_powiad *p)
{
    const char *t = (const char *)b;
    size_t dt = n >= C1_POWIAD_MIN && n <= C1_POWIAD_MAKS ? strnlen(t, n) : 0, dr;
    if (dt == 0 || dt == n || dt > C1_POWIAD_TYTUL)
        return -1;
    dr = n - dt - 1;
    if (dr > C1_POWIAD_TRESC || !dobry(t, dt) || !dobry(t + dt + 1, dr)) /* a second NUL is a control character */
        return -1;
    memset(p, 0, sizeof *p);
    memcpy(p->tytul, t, dt);
    memcpy(p->tresc, t + dt + 1, dr);
    return 0;
}

size_t c1_powiad_zapisz(const struct c1_powiad *p, uint8_t *b, size_t maks)
{
    size_t dt = strnlen(p->tytul, sizeof p->tytul), dr = strnlen(p->tresc, sizeof p->tresc), n = dt + 1 + dr;
    struct c1_powiad proba;
    if (dt > C1_POWIAD_TYTUL || dr > C1_POWIAD_TRESC || n > maks)
        return 0;
    memcpy(b, p->tytul, dt + 1);
    memcpy(b + dt + 1, p->tresc, dr);
    return c1_powiad_czytaj(b, n, &proba) == 0 ? n : 0;
}

/* Characters that only change the look of the one before them: C1 draws none of them. */
static int bez_znaczenia(uint32_t k)
{
    return (k >= 0xfe00 && k <= 0xfe0f) || (k >= 0x1f3fb && k <= 0x1f3ff);
}

static int odstep(uint32_t k)
{
    return k == ' ' || (k >= '\t' && k <= '\r') || k == 0xa0 || (k >= 0x2000 && k <= 0x200a) || k == 0x2028 || k == 0x2029 ||
           k == 0x202f || k == 0x205f || k == 0x3000;
}

/* `t` as C1 keeps it, at most `maks` bytes and the end. */
static void popraw(const char *t, char *wy, size_t maks)
{
    size_t dl = t != NULL ? strlen(t) : 0, n = 0, ciecie = 0;
    int przerwa = 0;
    for (size_t i = 0; i < dl;) {
        uint32_t k = 0;
        size_t d = c1_napis_znak((const unsigned char *)t + i, dl - i, &k);
        const char *z = t + i;
        i += d > 0 ? d : 1;
        if (d > 0 && odstep(k)) {
            przerwa = n > 0;
            continue;
        }
        if (d == 0 || !c1_napis_dobry(z, d) || bez_znaczenia(k))
            continue;
        if (n + (size_t)przerwa + d > maks) { /* the text goes on: "…" after the last letter it fits behind */
            memset(wy + ciecie, 0, n - ciecie); /* nothing of the rest stays behind the end */
            memcpy(wy + ciecie, WIELOKROPEK, sizeof WIELOKROPEK);
            return;
        }
        if (przerwa)
            wy[n++] = ' ';
        memcpy(wy + n, z, d);
        n += d;
        przerwa = 0;
        if (n + sizeof WIELOKROPEK - 1 <= maks)
            ciecie = n;
    }
    wy[n] = '\0';
}

int c1_powiad_popraw(const char *tytul, const char *tresc, struct c1_powiad *p)
{
    memset(p, 0, sizeof *p);
    popraw(tytul, p->tytul, C1_POWIAD_TYTUL);
    if (p->tytul[0] == '\0')
        popraw(tresc, p->tytul, C1_POWIAD_TYTUL);
    else
        popraw(tresc, p->tresc, C1_POWIAD_TRESC);
    return p->tytul[0] != '\0' ? 0 : -1;
}
