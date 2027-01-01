/* C1 — text files in the encodings of old programs (0.30.0): which one a file is in, told from its bytes alone, and the text
 * as UTF-8 — the only encoding C1 keeps and writes. UTF-8; UTF-16 with its mark (Notepad's "Unicode"); Windows-1250 and
 * ISO 8859-2, the two one-byte encodings of Polish. c1_dok_typ asks whether it is a text at all; Notatki and the details
 * in Pliki show it. Untrusted bytes: nothing is read past `n` (fuzz_dokument.c). */
#ifndef C1_TEKST_KOD_H
#define C1_TEKST_KOD_H

#include <stddef.h>
#include <stdint.h>

enum c1_kod {
    C1_KOD_INNY = 0, /* not a text (or in an encoding C1 does not know) */
    C1_KOD_UTF8,
    C1_KOD_UTF16LE,
    C1_KOD_UTF16BE,
    C1_KOD_WIN1250,
    C1_KOD_ISO2,
};

/* The encoding of a file of `calosc` bytes by its first `n`. A character cut by the end of the sample does not count. */
enum c1_kod c1_kod_tekstu(const uint8_t *p, size_t n, uint64_t calosc);

/* p[0..n) in `kod` as UTF-8 into c, without the mark at the start: its length, or SIZE_MAX when it is longer than `miejsce`.
 * A cut last character is left out; what is no character at all becomes U+FFFD. */
size_t c1_na_utf8(enum c1_kod kod, const uint8_t *p, size_t n, char *c, size_t miejsce);

/* "Windows-1250"… — a name, the same in every language. */
const char *c1_kod_nazwa(enum c1_kod kod);

#endif
