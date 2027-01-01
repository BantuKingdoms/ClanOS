/* C1 przybornik — numbers for people, as the language in force writes them (c1_jezyk.h): "1 234,5" in Polish,
 * "1,234.5" in English. One place for every window that shows a number (Zasoby, Ustawienia, Kalkulator, Pliki, Podgląd). Pure functions
 * (host test: testy/host/test_kalkulator.c). */
#ifndef C1_LICZBA_H
#define C1_LICZBA_H

#include <stddef.h>
#include <stdint.h>

#include "c1_jezyk.h" /* c1_odmiana: the noun after a number */

/* "12,5" from tenths (126 → "12,6"; -5 → "-0,5"). */
void c1_dziesietne(char *buf, size_t n, long dziesiate);

/* `v` with at most `cyfr` (1..15) significant digits, trailing zeros removed, thousands grouped;
 * "1,5e20" when that would need more than 15 digits before or 9 zeros after the comma; "-0" is "0".
 * Returns 0, or -1 for infinity / not-a-number (buf: "?"). */
int c1_liczba(double v, int cyfr, int grupuj, char *buf, size_t n);

/* "3 h 20 min", "45 min" — minutes as people read them. */
void c1_minuty(char *buf, size_t n, long minuty);
/* The size of a file: "512 B", "12 KB", "1,4 MB", "2,1 GB" (Pliki, Podgląd). */
void c1_rozmiar_tekst(uint64_t bajty, char *buf, size_t n);
/* Memory in MiB: "850 MB", "1,2 GB" (Zasoby; gui's "Mało pamięci" — 0.10.1 step 3). */
void c1_pamiec_tekst(char *buf, size_t n, int32_t mib);

/* The battery state (C1_BAT_*) in words: "Na baterii", "Ładowanie"… — one text for every window
 * (Ustawienia, Zasoby); an unknown value is "Stan nieznany". */
const char *c1_bateria_stan(int stan);

#endif
