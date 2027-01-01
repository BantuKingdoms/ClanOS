/* C1 przybornik — the elements of a surface for the screen's description (0.10.2 step 2, ADR 0045; format c1_opis.h).
 * One table per surface, filled where the element is drawn (T4: c1_przycisk, the rows of c1_menu, the window frame's
 * buttons, c1_segment — and the shell's own panels with c1_el), sent to ekran with the commit when it changed — only
 * while ekran asks (C1_UST_OPIS = 1: the test image with its test client). Otherwise every call returns at once and
 * nothing is allocated. Names are only C1's own words (labels, titles): never what the user typed, file or session
 * names (invariant 8). */
#ifndef C1_OPIS_KLIENT_H
#define C1_OPIS_KLIENT_H

#include <stdint.h>

#include "c1_opis.h"

struct c1_klient;
struct c1_powierzchnia;

/* Surface p's table from scratch (a full drawing of it starts); `nazwa`: the surface's own name (a window: its title,
 * a panel: "Menu Start"…; NULL: none). Makes p the surface c1_el adds to. */
void c1_el_od_nowa(struct c1_powierzchnia *p, const char *nazwa);
/* The surface c1_el adds to (c1_pow_rysuj sets it; a program drawing two surfaces at once sets it itself). */
void c1_el_cel(struct c1_powierzchnia *p);
/* An element of the current surface (its coordinates; cut to the surface; a name C1 cannot describe is left out). */
void c1_el(enum c1_el_rodzaj rodzaj, const char *nazwa, int32_t x, int32_t y, int32_t w, int32_t h, unsigned stan);
/* 0.26.0: from now on elements are given in a part of the surface that begins at y and is wys high (c1_przewijane.h): put
 * at their place on the surface and cut to the part; one less than half visible is left out (a test clicks the middle).
 * wys 0: the whole surface again. */
void c1_el_widok(int32_t y, int32_t wys);

/* przybornik itself (c1_klient.c): setting C1_UST_OPIS came; a commit of p (sends its table when it changed); p goes. */
void c1_opis_ustaw(int wlaczony);
int c1_opis_wlaczony(void);
void c1_opis_wyslij(struct c1_klient *k, struct c1_powierzchnia *p);
void c1_opis_usun(struct c1_powierzchnia *p);

#endif
