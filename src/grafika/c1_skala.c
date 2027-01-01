/* C1 — the interface scale of this process (ADR 0089). See c1_skala.h. */
#include "c1_skala.h"

#define C1_SKALA_PROCENT(nr, procent) procent,
static const int procenty[C1_SKALE_LICZBA] = { C1_SKALE(C1_SKALA_PROCENT) };
#undef C1_SKALA_PROCENT

static int skala = 100;
static enum c1_skala_nr skala_nr = C1_SKALA_100;

int c1_skala_nr_z(int procent)
{
    int i;
    for (i = 0; i < C1_SKALE_LICZBA; i++)
        if (procenty[i] == procent)
            return i;
    return -1;
}

int c1_skala_ustaw(int procent)
{
    int nr = c1_skala_nr_z(procent);
    if (nr < 0)
        return -1;
    skala = procent;
    skala_nr = (enum c1_skala_nr)nr;
    return 0;
}

int c1_skala(void)
{
    return skala;
}

enum c1_skala_nr c1_skala_nr(void)
{
    return skala_nr;
}

/* floor(a / b) for b > 0 (C division rounds towards zero) */
static int32_t podloga(int64_t a, int64_t b)
{
    return (int32_t)(a >= 0 ? a / b : -((-a + b - 1) / b));
}

int32_t c1_na_ekran_w(int32_t v, int procent)
{
    return procent == 100 ? v : podloga((int64_t)v * procent + 50, 100);
}

int32_t c1_na_ekran(int32_t v)
{
    return c1_na_ekran_w(v, skala);
}

float c1_na_ekran_f(float v)
{
    return skala == 100 ? v : v * (float)skala / 100.0f;
}

/* The smallest x with round(x · s) >= v: x >= (v - 1/2) / s, i.e. ceil((200 v - 100) / 2S). */
int32_t c1_na_interfejs_w(int32_t v, int procent)
{
    return procent == 100 ? v : podloga((int64_t)v * 200 - 100 + 2 * procent - 1, 2 * procent);
}

int32_t c1_na_interfejs(int32_t v)
{
    return c1_na_interfejs_w(v, skala);
}

/* Interface pixel x covers the screen pixels [round(x · s), round((x + 1) · s)); v lies in the largest x with
 * round(x · s) <= v, i.e. x < (v + 1/2) / s: x = ceil((2v + 1) · 100 / 2S) - 1 = floor((200 v + 99) / 2S). */
int32_t c1_punkt_interfejsu(int32_t v)
{
    return skala == 100 ? v : podloga((int64_t)v * 200 + 99, 2 * skala);
}
