/* C1 strefa — films by the card: the link to the zone's film decoder (filmy_lacze.c; 0.13.2 step 3, ADR 0063). */
#ifndef C1_STREFA_FILMY_LACZE_H
#define C1_STREFA_FILMY_LACZE_H

#include <stdint.h>

#include "c1_filmy.h"

/* At the start (gpu_lacze_start, a session with a graphics broker; before the machine runs): what the card decodes —
 * 0 and *z (the capset C1_FILMY), or -1 (no film context: *z is all 0). */
int filmy_lacze_start(struct c1_filmy_zbior *z);
/* struct most_lacze's films (the gpu thread): the shared memory of film context k, a command (its answer into that
 * memory), the context's end */
int filmy_lacze_wspolna(uint32_t k, uint64_t rozmiar, int *fd);
void filmy_lacze_polecenie(uint32_t k, const struct c1_kf_polecenie *p, int fd, int blad);
void filmy_lacze_koniec(uint32_t k);
void filmy_lacze_podsumowanie(void);  /* at the end: the numbers to the log */
uint32_t filmy_lacze_klatki(void);    /* 0.25.5: frames the decoder took since the start (Zasoby; any thread) */
/* nadzorca's answer to the request for the decoder (polaczenia.c, the main thread): its channel (fd ≥ 0, duplicated
 * here) or a refusal (-1, `powod`: C1_STREFA_ODM_* — LIMIT: the decoder before still ends, ask again) */
void filmy_od_nadzorcy(int fd, int powod);

#endif
