/* C1 — the list of a folder on a USB stick (0.8.0 step 3). See c1_pendrive.h. */
#include "c1_pendrive.h"

#include <string.h>

#include "c1_bytes.h"

const char *c1_pen_system(int rodzaj)
{
    switch (rodzaj) {
    case 12: return "FAT12";
    case 16: return "FAT16";
    case 32: return "FAT32";
    case C1_WOL_EXFAT: return "exFAT";
    case C1_WOL_NTFS: return "NTFS";
    default: return "?";
    }
}

size_t c1_pen_lista_zapisz(const struct c1_pen_wpis *w, int n, uint32_t folder, int wiecej, uint8_t *buf)
{
    memcpy(buf, "K1P2", 4);
    c1_write32(buf + 4, (uint32_t)n);
    c1_write32(buf + 8, folder);
    c1_write32(buf + 12, wiecej ? 1u : 0u);
    for (int i = 0; i < n; i++) {
        uint8_t *b = buf + C1_PEN_LISTA_NAGL + (size_t)i * C1_PEN_WPIS_BAJTY;
        memset(b, 0, C1_PEN_WPIS_BAJTY);
        c1_write32(b, w[i].id);
        b[4] = w[i].rodzaj;
        b[5] = w[i].typ;
        c1_write64(b + 8, w[i].rozmiar);
        c1_write64(b + 16, (uint64_t)w[i].czas);
        c1_write64(b + 24, w[i].polozenie);
        memcpy(b + 32, w[i].nazwa, strnlen(w[i].nazwa, C1_DOK_NAZWA - 1));
    }
    return C1_PEN_LISTA_NAGL + (size_t)n * C1_PEN_WPIS_BAJTY;
}

static int wpis_czytaj(const uint8_t *b, uint32_t folder, struct c1_dok_wpis *w)
{
    size_t n = strnlen((const char *)b + 32, C1_DOK_NAZWA), i;
    memset(w, 0, sizeof *w);
    for (i = n; i < C1_DOK_NAZWA; i++)
        if (b[32 + i] != 0)
            return -1; /* bytes after the NUL */
    w->id = c1_read32(b);
    w->rodzaj = b[4];
    w->typ = b[5];
    w->rozmiar = c1_read64(b + 8);
    w->zmieniono = (int64_t)c1_read64(b + 16);
    w->rodzic = folder;
    w->pochodzenie = C1_POCH_PENDRIVE;
    if (w->id < C1_DOK_PIERWSZY || w->id > C1_PEN_ID_MAKS || w->id == folder || b[6] != 0 || b[7] != 0 || w->zmieniono < 0 ||
        n >= C1_DOK_NAZWA || !c1_dok_nazwa_poprawna((const char *)b + 32, n) ||
        (w->rodzaj == C1_DOK_PLIK ? w->typ < 1 || w->typ > C1_TYPY_MAKS || w->rozmiar > INT64_MAX
                                  : w->rodzaj != C1_DOK_FOLDER || w->typ != 0 || w->rozmiar != 0)) {
        memset(w, 0, sizeof *w);
        return -1;
    }
    memcpy(w->nazwa, b + 32, n);
    return 0;
}

int c1_pen_lista_czytaj(const uint8_t *buf, size_t dl, uint32_t folder, struct c1_dok_wpis *w, uint64_t *polozenia, int maks,
                        int *wiecej)
{
    uint32_t n, flagi;
    if (dl < C1_PEN_LISTA_NAGL || memcmp(buf, "K1P2", 4) != 0)
        return -1;
    n = c1_read32(buf + 4);
    flagi = c1_read32(buf + 12);
    if (n > C1_PEN_WPISOW || (int)n > maks || dl != C1_PEN_LISTA_NAGL + (size_t)n * C1_PEN_WPIS_BAJTY ||
        c1_read32(buf + 8) != folder || flagi > 1)
        return -1;
    for (int i = 0; i < (int)n; i++) {
        if (wpis_czytaj(buf + C1_PEN_LISTA_NAGL + (size_t)i * C1_PEN_WPIS_BAJTY, folder, &w[i]) != 0)
            return -1;
        if (polozenia != NULL)
            polozenia[i] = c1_read64(buf + C1_PEN_LISTA_NAGL + (size_t)i * C1_PEN_WPIS_BAJTY + 24);
        for (int j = 0; j < i; j++)
            if (w[j].id == w[i].id)
                return -1;
    }
    *wiecej = (int)flagi;
    return (int)n;
}
