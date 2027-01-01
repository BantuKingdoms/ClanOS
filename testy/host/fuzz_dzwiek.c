/* libFuzzer harness: the sound service's side of a client's stream (src/wspolne/c1_dzwiek.c; 0.12.0 step 1). The input is
 * what a hostile client does: each 3 bytes a step — write N frames (ZAPISANO, any N the message allows) or take a period —
 * the ring itself filled with the input. The count may never say more waits than the ring holds, a take never gives more
 * than waits, and mixing and the output never overflow (UBSan). Step 2: the same bytes as the record gui remembers in
 * skarbiec (D5; 0.12.3 step 2: C1G2 with the equalizer's bands) — what is read is always within its ranges. 0.12.3 (ADR 0055): the ring in either format (F32: any
 * bytes — NaN, infinities, huge numbers), the path in floats — the sum always a finite number, never beyond ±1.0 after
 * the limiter, the card's samples of any width within its bytes (ASan). */
#include <stdlib.h>
#include <string.h>

#include <math.h>

#include "c1_dzw_tor.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const int czest[] = { 48000, 88200, 96000, 176400, 192000 };
    static uint8_t pamiec[C1_DZW_PIERSCIEN_MAKS * C1_DZW_RAMKA_MAKS], kopia[C1_DZW_OKRES_MAKS * C1_DZW_RAMKA_MAKS],
        wyj[C1_DZW_OKRES_MAKS * C1_DZW_KANALY * 4];
    static float suma[C1_DZW_OKRES_MAKS * C1_DZW_KANALY];
    uint32_t okres, ramki; /* of the rate of this input (0.30.0) */
    struct c1_dzw_pierscien p;
    struct c1_dzw_ogranicznik o;
    struct c1_dzw_dither d;
    int format;
    uint32_t ramka;
    struct c1_dzw_zapamietane z;
    if (c1_dzw_zapamietane_czytaj(data, size, &z) == 0)
        for (int w = C1_DZW_WYJSCIE_GLOSNIKI; w <= C1_DZW_WYJSCIE_MAKS; w++)
            for (int i = -1; i < C1_KOR_PASMA_N; i++) /* 0.12.3 step 2: C1G2 — the equalizer's bands too */
                if (i < 0 ? z.glosnosc[w] < 0 || z.glosnosc[w] > C1_DZW_GLOSNOSC_MAKS || (z.wyciszone[w] != 0 && z.wyciszone[w] != 1)
                          : z.korektor[w][i] > C1_KOR_MAKS || z.korektor[w][i] < -C1_KOR_MAKS)
                    abort();
    if (size < 4)
        return 0;
    c1_dzw_pierscien_start(&p, czest[data[1] % 5]);
    okres = c1_dzw_okres(czest[data[1] % 5]);
    ramki = p.ramki;
    memcpy(&p.zapisane, data, 4); /* any starting point: the counters wrap */
    p.pobrane = p.zapisane;
    format = data[0] & 1;
    ramka = c1_dzw_ramka_bajty(format);
    for (size_t i = 0; i < sizeof pamiec; i++)
        pamiec[i] = data[i % size];
    c1_dzw_ogranicznik_start(&o);
    c1_dzw_dither_start(&d);
    for (size_t i = 4; i + 3 <= size; i += 3) {
        uint32_t n = (uint32_t)data[i + 1] | (uint32_t)data[i + 2] << 8, przed = c1_dzw_czeka(&p);
        if (data[i] & 1) {
            n = 1 + n % C1_DZW_PIERSCIEN_MAKS; /* ZAPISANO's range */
            if (c1_dzw_zapisano(&p, n) == 0 ? przed + n > ramki : przed + n <= ramki)
                abort();
        } else {
            uint32_t w = c1_dzw_pobierz(&p, pamiec, ramka, kopia, okres);
            if (w > przed || w > okres || c1_dzw_czeka(&p) != przed - w)
                abort();
            memset(suma, 0, sizeof suma);
            for (int k = 0; k < 12; k++) /* as many streams as the service has clients, each loud */
                c1_dzw_dodaj(suma, kopia, format, w, 1.0f);
            for (size_t k = 0; k < (size_t)w * C1_DZW_KANALY; k++)
                if (!isfinite(suma[k]) || fabsf(suma[k]) > 12.0f)
                    abort();
            c1_dzw_glosnosc(suma, okres, c1_dzw_wzmocnienie(data[i + 1] % 128, data[i + 2] & 1));
            c1_dzw_ogranicz(&o, suma, okres);
            for (size_t k = 0; k < okres * C1_DZW_KANALY; k++)
                if (fabsf(suma[k]) > 1.0f)
                    abort();
            c1_dzw_na_karte(wyj, suma, okres, 2 + data[i + 1] % 3, 16 + data[i + 2] % 9, &d);
        }
        if (c1_dzw_czeka(&p) > ramki)
            abort();
    }
    return 0;
}
