/* C1 przybornik — where one is, in one line: "Dokumenty  ›  Projekt  ›  Zdjęcia" (Pliki, Wybór pliku). Host test:
 * testy/host/test_przeciaganie.c. */
#ifndef C1_SCIEZKA_H
#define C1_SCIEZKA_H

#include <stddef.h>
#include <stdint.h>

#include "c1_rysuj.h"

#define C1_SCIEZKA_BAJTY 1024

/* The line made of the `n` names (nazwy[0]: the folder shown, nazwy[n - 1]: the place it is in) that fits `szer`
 * interface px. When all do not fit, the middle goes: the place, "…" and as many of the last folders as there is room
 * for; the folder shown always stays (c1_tekst cuts its name when even that is too wide). */
void c1_sciezka_tekst(const char *const *nazwy, int n, enum c1_cz cz, int32_t szer, char t[C1_SCIEZKA_BAJTY]);

#endif
