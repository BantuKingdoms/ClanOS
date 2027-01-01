/* C1 — the parts of c1_dok_typ (c1_dokument.h) that know the formats of office programs (0.28.7): packages and binary
 * files in c1_dok_biuro.c, formats written as text in c1_dok_tekst.c. Every one gets the first `n` bytes of the content
 * and reads nothing past them; C1_TYP_* or 0 for "not one of mine". */
#ifndef C1_DOK_ROZP_H
#define C1_DOK_ROZP_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* 1 when the `n` bytes at `p` start with the text `t`. */
static inline int c1_zaczyna(const uint8_t *p, size_t n, const char *t)
{
    size_t d = strlen(t);
    return n >= d && memcmp(p, t, d) == 0;
}

/* A ZIP: OpenDocument, Office Open XML, OpenOffice 1.x, iWork, CorelDRAW, EPUB; else C1_TYP_ZIP. */
int c1_dok_zip(const uint8_t *p, size_t n);
/* A file system in a file (OLE2): Word, Excel, PowerPoint 97–2003, Visio, Publisher, Works, StarOffice. */
int c1_dok_ole(const uint8_t *p, size_t n);
/* The other binary formats LibreOffice reads: WordPerfect, Lotus 1-2-3, Quattro Pro, dBase, EMF, WMF, Photoshop, TIFF… */
int c1_dok_binarny(const uint8_t *p, size_t n);
/* A format written as text: HTML, SVG and other XML, CSV, DIF, SYLK, DXF, EPS. `calosc`: the size of the whole file. */
int c1_dok_tekstowy(const uint8_t *p, size_t n, uint64_t calosc);

#endif
