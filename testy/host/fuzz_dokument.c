/* libFuzzer harness for the list of files from skarbiec (src/wspolne/c1_dokument.c, 0.8.0): Pliki and the desktop
 * read it; arbitrary bytes are refused or give entries that are sane and write back as the same bytes. Also the
 * name check and the type of content never read past the input; a name repaired (0.8.1, entries at start) is always
 * empty or valid. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "c1_dokument.h"
#include "c1_tekst_kod.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static struct c1_dok_wpis w[C1_DOK_MAKS];
static uint8_t b[C1_DOK_LISTA_MAKS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    uint32_t kosz;
    char nazwa[C1_DOK_NAZWA];
    int n = c1_dok_lista_czytaj(data, size, w, C1_DOK_MAKS, &kosz);
    (void)c1_dok_nazwa_poprawna((const char *)data, size);
    c1_dok_nazwa_popraw((const char *)data, size, nazwa);
    if (nazwa[0] != '\0' && !c1_dok_nazwa_poprawna(nazwa, strlen(nazwa)))
        abort();
    (void)c1_dok_typ(data, size, size + (size & 1));
    for (int kod = C1_KOD_UTF8; kod <= C1_KOD_ISO2 && size <= sizeof b; kod++) { /* 0.30.0: always UTF-8 without a NUL of its own */
        size_t miejsce = size > 0 ? data[0] * 64u : 0, dl = c1_na_utf8((enum c1_kod)kod, data, size, (char *)b, miejsce), i = 0, d = 1;
        uint32_t k;
        for (; dl != SIZE_MAX && i < dl && d > 0; i += d)
            d = c1_dok_utf8(b + i, dl - i, &k);
        if (dl != SIZE_MAX && (dl > miejsce || i != dl))
            abort();
    }
    if (n < 0)
        return 0;
    for (int i = 0; i < n; i++)
        if (!c1_dok_nazwa_poprawna(w[i].nazwa, strlen(w[i].nazwa)) || w[i].rozmiar > C1_DOK_MAKS_BAJTY ||
            (w[i].rodzaj != C1_DOK_PLIK && w[i].rodzaj != C1_DOK_FOLDER))
            abort();
    if (c1_dok_lista_zapisz(w, n, kosz, b) != size || memcmp(b, data, size) != 0)
        abort();
    return 0;
}
