/* C1 przybornik — where a window that shows files (Podgląd, Muzyka) reads them from (0.30.0, ADR 0116): skarbiec (its fd 4)
 * and, while a file of a USB stick is open in it, the stick's czytnik, whose channel comes with PLIK_PENDRIVE. czytnik
 * answers as skarbiec does (DOK_SPIS → DOK_LISTA, DOK_CZYTAJ → DOK_TRESC), so the window has one way to read; only one of
 * the two is used at a time, the messages of the other one are dropped. What comes is checked here (c1_odbierz_komunikat,
 * c1_dok_lista_czytaj). */
#ifndef C1_ZRODLO_H
#define C1_ZRODLO_H

#include <stdint.h>

#include "c1_aplikacja.h"
#include "c1_dokument.h"
#include "c1_komunikat.h"

struct c1_zrodlo {
    /* the window's: */
    struct c1_apl *apl;
    int kanal_skarbca, kanal_pendrive; /* their places in apl->kanaly; the window's `dane` there calls c1_zrodlo_odbierz */
    void (*jeden)(const struct c1_komunikat *k, int fd); /* a message of the source used now (the fd is closed after) */
    void (*zmiana)(int pendrive); /* another source from now on (1: a stick): nothing of the old one stays */
    /* its own: */
    int skarbiec, pendrive;       /* their fds, -1: none */
    int na_pendrivie;             /* the stick is the source now */
    int czeka, znowu;             /* a DOK_SPIS without its answer; one more to send after it */
    uint32_t czytany;             /* a DOK_CZYTAJ without its answer: the file (0: none) */
    uint32_t czytany_kawalek, otwarc;
};

int c1_zrodlo_start(struct c1_zrodlo *z, int fd_skarbca); /* 0, or -1: no channel to skarbiec */
void c1_zrodlo_wyslij(struct c1_zrodlo *z, int typ, uint32_t obiekt, int32_t a, int32_t b); /* DOK_*; WYBIERZ: skarbiec */
void c1_zrodlo_spis(struct c1_zrodlo *z); /* DOK_SPIS, one at a time */
void c1_zrodlo_odbierz(struct c1_zrodlo *z);
/* A message of the window's fd 5: PLIK_OTWORZ (skarbiec is the source again) or PLIK_PENDRIVE with its channel `fd` (taken).
 * The file to open, 0: none. */
uint32_t c1_zrodlo_plik(struct c1_zrodlo *z, const struct c1_komunikat *k, int fd);
void c1_zrodlo_do_skarbca(struct c1_zrodlo *z); /* skarbiec is the source again */
/* The list of a DOK_LISTA into `w`: how many entries, or -1. The entries of a stick get a generation no other file has. */
int c1_zrodlo_lista(struct c1_zrodlo *z, const struct c1_komunikat *k, int fd, struct c1_dok_wpis *w, int maks);

#endif
