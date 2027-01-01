/* C1 — the release announcement (0.10.5 step 2, ADR 0046 T3): a small signed file in every release on GitHub
 * (c1-ogloszenie.bin). C1 reads it from the newest release (releases/latest/download/…), and only the writing program
 * (src/instalator/siec.c) checks its signature; Ustawienia and gui get it from nadzorca after that check and read it
 * with the same parser (the texts are checked again: fail closed).
 *
 * At most C1_OGL_MAKS bytes, little-endian:
 *    0 "K1O1"            32 package bytes (u64)          88 number of descriptions n (u32, 0..C1_OGL_OPISOW_MAKS)
 *    4 format 1 or 2     40 release time (u64, s)        92 signed bytes dl (u32): the header and the descriptions
 *    8 version           48 SHA-256 of the package       96 format 2: signed at (u64, s, not 0); format 1: zeros
 *   12 flags (C1_OGL_*)  80 key id (BLAKE2b-64), zeros   104..127 zeros
 *   16 build id (16 B: the same as the release's manifests)      if unsigned
 *  128 n descriptions, each: version (u32), kind (C1_OGL_OPIS / C1_OGL_POPRAWKI), text bytes (u32), the text (UTF-8,
 *      no NUL), zeros up to a multiple of 4. Versions newest first, each older than the one before, none newer than
 *      the announcement's.
 *   dl EdDSA signature (Monocypher, BLAKE2b) over bytes 0..dl-1; the file is exactly dl + 64 bytes.
 * The package's name is not here: C1 makes it from the version alone (c1-v<w>/c1-<w>.c1a) — no text from the network
 * goes into an address. Pure functions (host test + fuzzing); the signature: c1_ogloszenie_podpis.c (Monocypher).
 *
 * Two files in every release since 0.13.0 (ADR 0056, T1): c1-ogloszenie.bin — format 1, for C1 up to 0.12.x (its reader
 * refuses anything else, so it never changes), and c1-ogloszenie2.bin — format 2, the only one C1 0.13+ asks for: the
 * same fields and the time it was signed. The workflow "Daily announcement" signs that file again every day with a fresh
 * time (narzedzia/wydanie odswiez); C1 takes no announcement signed more than C1_OGL_WAZNE ago ("Nie mogę sprawdzić, czy
 * masz najnowszą wersję") — an old one shown to C1 by the network cannot hold it on an old version for longer. */
#ifndef C1_OGLOSZENIE_H
#define C1_OGLOSZENIE_H

#include <stddef.h>
#include <stdint.h>
#include "c1_jezyk.h"

#define C1_OGL_MAKS 8192u
#define C1_OGL_NAGLOWEK 128u
#define C1_OGL_OPISOW_MAKS 8u
#define C1_OGL_TEKST_MAKS 400u
#define C1_OGL_PACZKA_MAKS (512ull << 20)
#define C1_OGL_NOWA_LINIA 1u /* flag: a new line of the Linux kernel (the question says so — T3, T11) */
/* 0.22.0 step 3 (ADR 0090 pkt 8): flag of format 2 only — the announcement of the Beta update branch (download/c1-galaz-beta/…).
 * The parser takes it; whether it fits the branch C1 listens to, the writing program decides. C1 up to 0.21.x refuses any
 * announcement with it (an unknown flag), and the frozen reader of 0.12.3 any of format 2. */
#define C1_OGL_BETA 2u
#define C1_OGL_FLAGI (C1_OGL_NOWA_LINIA | C1_OGL_BETA)
/* The chain of releases (0.13.0, ADR 0056): how long an announcement of format 2 is fresh after it was signed (T1), and
 * how long a new version waits on the disk after C1 first saw it before "Zainstaluj" (the owner's D1: A — 20 minutes,
 * the time to stop a release nobody meant: delete it on GitHub, and no laptop installs it). */
#define C1_OGL_WAZNE (7u * 24u * 3600u)
#define C1_OGL_PRZED 3600u /* a time of signing at most this far ahead of C1's time still counts (clocks differ) */
#define C1_OGL_ZWLOKA (20u * 60u)
#define C1_OGL_PLIK "c1-ogloszenie2.bin" /* the file of format 2 in a release (c1-ogloszenie.bin: format 1) */
enum { C1_OGL_OPIS = 1, C1_OGL_POPRAWKI = 2 };

/* What C1 says for a release of fixes (the robot's — D13, T18): one sentence in C1, never from the network. */
#define C1_OGL_ZDANIE_POPRAWEK TS("Ta aktualizacja zawiera istotne poprawki dotyczące bezpieczeństwa i jakości.")

struct c1_ogl_opis {
    uint32_t wersja, rodzaj, dl;
    char tekst[C1_OGL_TEKST_MAKS + 1]; /* NUL ended */
};

struct c1_ogloszenie {
    uint32_t format; /* 1 or 2 (c1_ogloszenie_zbuduj: 0 is 1) */
    uint64_t podpisano; /* format 2: when it was signed (s); 1: 0 */
    uint32_t wersja, flagi;
    uint8_t wydanie[16];
    uint64_t paczka_bajty, czas;
    uint8_t sha256[32];
    uint8_t klucz_id[8];
    uint32_t n, dl; /* descriptions; signed bytes */
    struct c1_ogl_opis opis[C1_OGL_OPISOW_MAKS];
};

/* 1: `t` (n bytes) is a text C1 shows as a description (T18): 1..C1_OGL_TEKST_MAKS bytes of valid UTF-8, only
 * characters of one table the fonts of C1 have (letters with the Polish ones, digits, space, plain punctuation), no
 * control characters, no address ("://", "www."). The build's tool refuses to sign what fails here. */
int c1_ogl_tekst_dobry(const char *t, size_t n);

/* Parses `n` bytes (everything but the signature: see c1_ogloszenie_podpis.c). 0 or -1. */
int c1_ogloszenie_czytaj(const uint8_t *b, size_t n, struct c1_ogloszenie *o);

/* 1: an announcement of format 2 signed at most C1_OGL_WAZNE before `teraz` (s) — fresh. A time of signing up to
 * C1_OGL_PRZED ahead of `teraz` counts as fresh (clocks differ a little); further ahead, or `teraz` 0 — not. Over the
 * network `teraz` is the HTTPS server's time (siec.c), never C1's own clock alone (audit 0.16.0, N4). */
int c1_ogl_swieze(const struct c1_ogloszenie *o, uint64_t teraz);

/* Builds the signed part (o->dl is set): its length, or 0 when `o` breaks a rule above or does not fit in `maks`. The
 * signature goes after it (c1_ogloszenie_podpisz). */
size_t c1_ogloszenie_zbuduj(struct c1_ogloszenie *o, uint8_t *b, size_t maks);

/* What C1 shows for the versions newer than `dziala` (T18): the newest first; fixes one after another as one line;
 * `wczesniejsze` = 1 when the announcement holds C1_OGL_OPISOW_MAKS of them and the oldest is still newer (the line
 * "oraz wcześniejsze zmiany"). */
struct c1_ogl_wiersz {
    uint32_t wersja;   /* the newest version of the line */
    int rodzaj;        /* C1_OGL_OPIS or C1_OGL_POPRAWKI */
    const char *tekst; /* C1_OGL_OPIS: its text; C1_OGL_POPRAWKI: C1_OGL_ZDANIE_POPRAWEK */
};
struct c1_ogl_wybor {
    int n, wczesniejsze;
    struct c1_ogl_wiersz w[C1_OGL_OPISOW_MAKS];
};
void c1_ogl_wybierz(const struct c1_ogloszenie *o, uint32_t dziala, struct c1_ogl_wybor *w);

#endif
