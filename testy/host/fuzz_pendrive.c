/* libFuzzer harness for the list czytnik sends to Pliki (src/wspolne/c1_pendrive.c, 0.8.0 step 3): arbitrary bytes
 * are refused, or give entries that are sane and write back as the same bytes. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "c1_bytes.h"
#include "c1_pendrive.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static struct c1_dok_wpis w[C1_PEN_WPISOW];
static struct c1_pen_wpis p[C1_PEN_WPISOW];
static uint64_t gdzie[C1_PEN_WPISOW];
static uint8_t b[C1_PEN_LISTA_MAKS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    uint32_t folder = size >= 12 ? c1_read32(data + 8) : 0;
    int wiecej, n = c1_pen_lista_czytaj(data, size, folder, w, gdzie, C1_PEN_WPISOW, &wiecej);
    if (n < 0)
        return 0;
    for (int i = 0; i < n; i++) {
        if (!c1_dok_nazwa_poprawna(w[i].nazwa, strlen(w[i].nazwa)) || w[i].id == 0 || w[i].rodzic != folder ||
            (w[i].rodzaj != C1_DOK_PLIK && w[i].rodzaj != C1_DOK_FOLDER))
            abort();
        p[i] = (struct c1_pen_wpis){ w[i].id, w[i].rodzaj, w[i].typ, w[i].rozmiar, w[i].zmieniono, gdzie[i], "" };
        memcpy(p[i].nazwa, w[i].nazwa, sizeof p[i].nazwa);
    }
    if (c1_pen_lista_zapisz(p, n, folder, wiecej, b) != size || memcmp(b, data, size) != 0)
        abort();
    return 0;
}
