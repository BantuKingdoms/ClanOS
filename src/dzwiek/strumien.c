/* C1 dzwiek — one client's stream: its ring and its rate (0.30.0, ADR 0118; the ring from klienci.c).
 *
 * The service counts the ring's frames itself (c1_dzw_pierscien) and copies them out before use: the client may write at
 * any time. A stream at the card's rate goes into the sum as it is, sample for sample. Another is brought to the card's
 * rate by the filter of the music decoder (c1_przelicz.c), a period at a time: exactly as many frames are taken from the
 * ring as the next period of the card needs. When the card's rate changes, the filter starts anew. */
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "dzwiek.h"
#include "c1_dzw_tor.h"
#include "c1_log.h"
#include "c1_przelicz.h"

/* The most frames one period can need: 192 kHz to a period of 1024 at 48 kHz, and the filter's first half beside them */
#define WEJSCIE_MAKS (C1_DZW_OKRES_MAKS + 1024u)

/* Exactly the ring's size in its format and rate, sealed against shrinking and growing (a shrunk ring would end us with
 * SIGBUS). */
int strumien_otworz(struct strumien *s, int fd, int format, int hz)
{
    size_t bajty = c1_dzw_pierscien_bajty(format, hz);
    struct stat st;
    int pieczecie = fcntl(fd, F_GET_SEALS);
    void *m;
    if (s->pierscien != NULL || fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || bajty == 0 ||
        (uint64_t)st.st_size != bajty || pieczecie < 0 ||
        (pieczecie & (F_SEAL_SHRINK | F_SEAL_GROW)) != (F_SEAL_SHRINK | F_SEAL_GROW))
        return -1;
    m = mmap(NULL, bajty, PROT_READ, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED)
        return -1;
    memset(s, 0, sizeof *s);
    s->pierscien = m;
    s->format = format;
    s->hz = hz;
    c1_dzw_pierscien_start(&s->p, hz);
    return 0;
}

void strumien_zamknij(struct strumien *s)
{
    if (s->pierscien != NULL)
        munmap((void *)(uintptr_t)s->pierscien, c1_dzw_pierscien_bajty(s->format, s->hz));
    c1_przelicz_usun(s->prz);
    memset(s, 0, sizeof *s);
}

/* The filter to the card's rate: the one there is, or a new one (the card changed). */
static struct c1_przelicz *przelicznik(struct strumien *s, int hz)
{
    if (s->prz != NULL && s->prz_hz == hz)
        return s->prz;
    c1_przelicz_usun(s->prz);
    s->prz = s->hz == hz ? NULL : c1_przelicz_nowe((uint32_t)s->hz, (uint32_t)hz);
    s->prz_hz = hz;
    if (s->prz == NULL && s->hz != hz)
        c1_log(TAG, "strumień %d Hz na karcie %d Hz: brak pamięci — cisza", s->hz, hz);
    return s->prz;
}

uint32_t strumien_okres(struct strumien *s, float *suma, uint32_t ramki, int hz, float wzm, unsigned long *zle)
{
    static uint8_t kopia[WEJSCIE_MAKS * C1_DZW_RAMKA_MAKS];
    static float wej[WEJSCIE_MAKS * C1_DZW_KANALY], wyj[C1_DZW_OKRES_MAKS * C1_DZW_KANALY];
    struct c1_przelicz *prz = przelicznik(s, hz);
    uint32_t ramka = c1_dzw_ramka_bajty(s->format), n;
    size_t potrzeba = ramki, dalo;
    if (s->hz == hz) {
        n = c1_dzw_pobierz(&s->p, s->pierscien, ramka, kopia, ramki);
        *zle += c1_dzw_dodaj(suma, kopia, s->format, n, wzm);
        s->dograny = s->zamyka && c1_dzw_czeka(&s->p) == 0;
        return n;
    }
    if (prz != NULL)
        potrzeba = c1_przelicz_potrzeba(prz, ramki);
    if (potrzeba > WEJSCIE_MAKS)
        potrzeba = WEJSCIE_MAKS;
    n = c1_dzw_pobierz(&s->p, s->pierscien, ramka, kopia, (uint32_t)potrzeba);
    if (prz == NULL) { /* no memory for the filter: silence, at about its pace */
        s->dograny = s->zamyka && c1_dzw_czeka(&s->p) == 0;
        return n;
    }
    memset(wej, 0, (size_t)n * C1_DZW_KANALY * sizeof *wej);
    *zle += c1_dzw_dodaj(wej, kopia, s->format, n, 1.0f); /* checked before the filter: finite, within ±1.0 */
    dalo = c1_przelicz(prz, wej, n, wyj, ramki);
    if (s->zamyka && c1_dzw_czeka(&s->p) == 0 && dalo < ramki) {
        dalo += c1_przelicz_koncz(prz, wyj + dalo * C1_DZW_KANALY, ramki - dalo);
        s->dograny = dalo < ramki;
    }
    for (size_t i = 0; i < dalo * C1_DZW_KANALY; i++)
        suma[i] += wyj[i] * wzm;
    return n;
}
