/* C1 przybornik — drawing for the native GUI processes (gui, applications), ADR 0008.
 *
 * All drawing goes into premultiplied ARGB8888 images (struct c1_obraz) that the screen process
 * composes. Shapes use signed distance functions for anti-aliased edges; text uses the build-time
 * bitmap fonts (c1_czcionka.h). Pure functions without system calls or allocation — tested on the
 * host with ASan/UBSan (testy/host/test_przybornik.c).
 *
 * Scale (ADR 0089, c1_skala.h): positions and sizes are interface px; the functions draw in screen px at the process's
 * scale — rectangles with each edge rounded (neighbours meet without a gap), outlines in whole pixels and at least 1 px,
 * circles, lines, icons and the C1 mark exactly scaled, text in the font set of the scale. The image itself (c1_obraz:
 * szer, wys, px) is in screen px. At 100 % nothing is converted. */
#ifndef C1_RYSUJ_H
#define C1_RYSUJ_H

#include <stddef.h>
#include <stdint.h>

#include "c1_czcionka.h"
#include "c1_grafika.h"
#include "c1_ikony.h"

/* 0xRRGGBB + alpha 0..255 → premultiplied ARGB. */
uint32_t c1_kolor(uint32_t rgb, uint32_t alfa);

void c1_wyczysc(struct c1_obraz *o, uint32_t kolor);
/* Blend `kolor` over a rectangle / rounded rectangle (radius r) / its outline (width g). */
void c1_prostokat(struct c1_obraz *o, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t kolor);
void c1_tlo_hasla(struct c1_obraz *o, int wariant); /* the password screen's background: a wallpaper, shaded; the whole image */
void c1_zaokraglony(struct c1_obraz *o, float x, float y, float w, float h, float r, uint32_t kolor);
void c1_obrys(struct c1_obraz *o, float x, float y, float w, float h, float r, float g, uint32_t kolor);
void c1_kolo(struct c1_obraz *o, float cx, float cy, float r, uint32_t kolor);
void c1_okrag(struct c1_obraz *o, float cx, float cy, float r, float g, uint32_t kolor);
/* A part of that outline (0.30.0): `ile` of the whole (0..1) from `od` (0: the top, clockwise), its ends round. */
void c1_luk(struct c1_obraz *o, float cx, float cy, float r, float g, float od, float ile, uint32_t kolor);
void c1_kreska(struct c1_obraz *o, float x0, float y0, float x1, float y1, float g, uint32_t kolor);
/* A filled triangle (0.24.0): smooth edges, the same colour in every pixel inside. */
void c1_trojkat(struct c1_obraz *o, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t kolor);
/* Soft shadow of a rounded rectangle cast `dy` pixels down, drawn only outside the rectangle itself
 * (panels of the shell are translucent: the shadow must not show through them). */
void c1_cien(struct c1_obraz *o, float x, float y, float w, float h, float r, float dy, float rozmycie, uint32_t alfa);

/* Text (UTF-8; invalid sequences are drawn as '?'). `y` is the baseline. Returns the advance in (interface) px.
 * With max_szer > 0 the text is cut and ended with "…" so that it fits. */
int32_t c1_tekst(struct c1_obraz *o, enum c1_cz cz, int32_t x, int32_t y, const char *utf8, uint32_t kolor,
                 int32_t max_szer);
int32_t c1_tekst_szer(enum c1_cz cz, const char *utf8);
/* The advance of one character in 1/64 interface px ('?' for one the font lacks): for a program that lays out text
 * itself (Notatki's word wrap). */
int32_t c1_znak_krok(enum c1_cz cz, uint32_t kod);
/* 0.31.0 (ADR 0123): the end of the whole sign that starts at byte `p` of UTF-8 `s` (n bytes), and the start of the one that
 * ends at `p`: a letter with its marks, an emoji with its look, skin colour and the emoji joined to it — one step of a cursor,
 * one Backspace. */
size_t c1_znak_koniec(const char *s, size_t n, size_t p);
size_t c1_znak_poczatek(const char *s, size_t p);
/* Whether a line may end between characters `a` and `b` that have no space between them: next to an ideograph or kana, but
 * never before a closing sign or after an opening one. */
int c1_mozna_lamac(uint32_t a, uint32_t b);
/* Decodes one UTF-8 code point at s (at most `n` bytes); returns its length (>= 1), *kod = U+FFFD
 * for invalid input. */
int c1_utf8(const char *s, uint32_t n, uint32_t *kod);
/* Appends code point `kod` as UTF-8; returns the number of bytes (0 if it does not fit). */
int c1_utf8_zapisz(uint32_t kod, char *dst, uint32_t miejsce);
/* Characters (not bytes) in the first `n` bytes of UTF-8 `s`. */
size_t c1_utf8_znaki(const char *s, size_t n);
/* Where the character holding byte `p` of UTF-8 `s` starts (p itself when it starts one; 0 at most):
 * for Backspace (c1_utf8_poczatek(s, dl - 1)) and for cutting text without splitting a character. */
size_t c1_utf8_poczatek(const char *s, size_t p);

void c1_ikona(struct c1_obraz *o, enum c1_ikona ik, float x, float y, float rozmiar, uint32_t kolor);
/* An application from the Sklep (the owner, 2026-12-03: "kolorowa wszędzie"): its sign in white on a circle of diameter
 * `srednica` at (x, y) in `kolo` (its zone's colour) — in the Sklep, the Start menu, on the bar and the desktop. */
void c1_ikona_w_kole(struct c1_obraz *o, enum c1_ikona ik, float x, float y, float srednica, uint32_t kolo);

/* The battery symbol over the wallpaper (top bar, password screen): a 22×12 body at (x, y) with its
 * terminal, filled to `procent` (no fill when < 0), the fill terracotta when `niska`. `alfa` 0..255. */
void c1_bateria(struct c1_obraz *o, float x, float y, int procent, int niska, uint32_t alfa);
/* A battery of one of two sizes: the top bar's (22 × 12) and the battery popup's (30 × 16); procent < 0 — no fill. */
enum c1_bateria_rodzaj { C1_BATERIA_PASEK, C1_BATERIA_DUZA };
void c1_bateria_rysuj(struct c1_obraz *o, enum c1_bateria_rodzaj rodzaj, float x, float y, int procent,
                      uint32_t kolor, uint32_t wypelnienie);

#endif
