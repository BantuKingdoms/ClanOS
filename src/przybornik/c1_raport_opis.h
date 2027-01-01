/* C1 — what the report onto a USB stick did, in words (0.13.0 step 4, ADR 0059): one text for the rescue screen
 * (src/logowanie/ratunek.c) and Ustawienia → Informacje. */
#ifndef C1_RAPORT_OPIS_H
#define C1_RAPORT_OPIS_H

#include <stddef.h>

/* `stan` C1_RAP_* (c1_komunikat.h), `e` the file's number 0..9 (ZAPISANY) or C1_INST_BLAD_* (BLAD): the sentence (in
 * `b`, n bytes, or a constant); NULL for C1_RAP_NIC — the window says itself what the report is for. */
const char *c1_raport_opis(int stan, int e, char *b, size_t n);

#endif
