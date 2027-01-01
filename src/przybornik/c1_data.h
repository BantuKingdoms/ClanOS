/* C1 przybornik — a date for people, in the language in force (c1_jezyk.h): "10.11.2026 14:03" in Polish,
 * "10 Nov 2026, 14:03" in English — the date of a file (Pliki, Podgląd). The names of days and months: c1_czas.h. */
#ifndef C1_DATA_H
#define C1_DATA_H

#include <stddef.h>
#include <stdint.h>

void c1_data_tekst(int64_t utc, char *buf, size_t n); /* local time */

#endif
