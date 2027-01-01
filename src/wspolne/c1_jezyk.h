/* C1 — the two languages of what the user sees (0.28.0, ADR 0100, docs/komponenty/jezyki.md).
 *
 * The Polish text stays in the code, where it is used; the English one is a line of languages/english/<part>.txt. The
 * build makes one table of them (scripts/locales.py → build/gen/c1_jezyk_dane.c: a hash of the Polish text → the English
 * one), linked into every program that draws, and refuses a text without its English pair:
 *   T("tekst")              a text for the user, in the language in force: in any expression;
 *   TS("tekst")             the same in a constant table, where no function may be called: c1_t(row) when it is drawn;
 *   TK("kontekst", "tekst") one Polish text that needs another English one in this place.
 * Never c1_t() on what the user wrote (a file name, a note). C1's log, reports, the names of its programs and of the
 * elements for tests stay Polish: plain literals.
 * The language is one number of the process: przybornik sets it when ekran sends C1_UST_JEZYK (c1_klient.c) — a change in
 * Ustawienia redraws every window, as a change of the theme does. */
#ifndef C1_JEZYK_H
#define C1_JEZYK_H

#include <stdint.h>

enum c1_jezyk { C1_JEZYK_POLSKI = 0, C1_JEZYK_ANGIELSKI = 1 };
#define C1_JEZYK_MAKS C1_JEZYK_ANGIELSKI

#define T(tekst) c1_t(tekst)
#define TS(tekst) tekst
#define TK(kontekst, tekst) c1_tk(kontekst, tekst)

/* The language in force: a number outside enum c1_jezyk is Polish. */
void c1_jezyk_ustaw(int jezyk);
int c1_jezyk(void);

/* The text in the language in force; a text without a pair (a mistake the build finds) as it is. */
const char *c1_t(const char *polski) __attribute__((format_arg(1)));
const char *c1_tk(const char *kontekst, const char *polski) __attribute__((format_arg(2)));

/* A name C1 gives until the user gives another ("Ogólna", a browser session): `wlasna` when it is the user's own, else
 * `domyslna` (a Polish text in TS(…) or a table) in the language in force. */
const char *c1_t_nazwa(const char *wlasna, const char *domyslna);

/* 1: `t` is drawn in English but looks Polish — it has a Polish letter or a short Polish word ("7 MB z 9 MB"), or it is a
 * Polish text of the table with another English one (a row drawn without c1_t). Only for the tests: przybornik logs it
 * (c1_klient.c, scripts/test-jezyk.sh). */
int c1_jezyk_polski_tekst(const char *t);
/* 1: `t` is one of the English texts of the table (cut on the screen, it is too long for its place). For the tests. */
int c1_jezyk_angielski_tekst(const char *t);
/* Called with every text drawn (c1_tekst; `uciety` — it did not fit and ends with "…"); NULL — nobody, always so outside
 * the tests. */
extern void (*c1_tekst_proba)(const char *utf8, int uciety);

/* How numbers are written: "12,5" and "1 234" in Polish, "12.5" and "1,234" in English. */
char c1_znak_dziesietny(void);
char c1_znak_tysiecy(void);

/* The noun after the number `n`: "1 plik", "3 pliki", "5 plików", "22 pliki" — in English the pair of `jeden` for one, of
 * `wiele` for the rest. The three forms are Polish texts in TS(…). */
const char *c1_odmiana(long n, const char *jeden, const char *kilka, const char *wiele);
/* The same always in Polish: for C1's log. */
const char *c1_odmiana_pl(long n, const char *jeden, const char *kilka, const char *wiele);

#endif
