/* C1 — the frames of a zone's files port (0.11.0 steps 2–5, ADR 0052): vsock port C1_PS_PORT between the agent in
 * the zone (src/strefa/agent, the test zone's gosc) and the zone's VMM (src/strefa/pliki.c, pliki_do.c). A stream of
 * frames, each a header of 8 bytes (type u16, zero u16, length of what follows u32; little-endian) and its fields; a
 * type's number means something else in each direction — the table C1_PS_RAMKI:
 *   from the zone:  ZGLOS    nr u32, size u64, dotyczy u32, name length u8 (1..C1_PS_NAZWA_MAKS), the name — a file to
 *                            move into Pliki; dotyczy: 0 a download, else C1's number of a file C1 sent (a changed
 *                            version of it — step 3, "Zapisać zmiany w oryginale?")
 *                   DANE     nr u32, 1..C1_PS_DANE_MAKS bytes of the file          — only after WYSLIJ
 *                   BRAK     nr u32                                                — it cannot be sent
 *                   ODEBRANY nr u32, result u32 (0 saved in the session, 1 not)    — the end of C1's file nr (step 3)
 *                   KOPIA    nr u32, length u32 (1..C1_SCHOWEK_MAKS), 0 u32  — step 5: a text copied in the zone (its
 *                            KOPIA_TEKST frames follow at once: BAJTY's layout, all of it); nr counts the copies
 *                   KOPIA_TEKST nr u32, 1..C1_PS_DANE_MAKS bytes of the text
 *                   WKLEJONE nr u32                                                — C1's text nr is the zone's selection now
 *                   OKNO     as ZGLOS: nr of the request, size 0, C1_OKNO_* (a program wants to open a file, or to save
 *                            one), the name it would give it (0 bytes when it opens) — 0.28.5: C1 shows its own window
 *                   POWIAD   nr u32, 2..C1_POWIAD_MAKS bytes (c1_powiad.h)     — a notification of its program (0.32.0)
 *                   POWIAD_KONIEC nr u32                                       — the program took it back
 *   from C1:        WYSLIJ   nr u32                                                — the user said yes
 *                   WYNIK    nr u32, result u32 (C1_PS_W_*)                        — the end of the zone's file nr
 *                   PLIK     nr u32, size u64, tryb u32 (C1_PS_TRYB_*), name length u8, the name — a file from Pliki
 *                            (step 3: "Wyślij do…", "Otwórz w…" — open it in a new tab; step 4: dropped on the window);
 *                            its bytes follow at once
 *                   BAJTY    nr u32, 1..C1_PS_DANE_MAKS bytes of C1's file nr
 *                   UPUSC    files u32 (1..C1_PRZ_DO_STREFY_MAKS), x u32, y u32 (0..C1_PS_POZ_MAKS) — step 4: the user
 *                            dropped that many files on the session's window at (x, y) of its picture; they follow as
 *                            PLIK with tryb UPUSC (nr in UPUSC is the count, not a file's number)
 *                   WKLEJ    nr u32, length u32 (1..C1_SCHOWEK_MAKS), source u32 (0 C1, a zone's number) — step 5: the
 *                            text of C1's clipboard for a Ctrl+V in the window (its WKLEJ_TEKST frames follow at once)
 *                   WKLEJ_TEKST nr u32, 1..C1_PS_DANE_MAKS bytes of it
 *                   MIEJSCE  as PLIK: nr of a file C1 will take from the zone, size 0, 0, the name the user gave it — the
 *                            answer to OKNO of a program that saves: what it saves now goes to the place picked in C1
 *                            (told as ZGLOS with dotyczy = nr); a file picked to open comes as PLIK with tryb OKNO
 *                   OKNO_KONIEC nr u32 of the request, result u32 (C1_OKNO_ANULOWANE, C1_OKNO_ODMOWA) — nothing picked
 *                   POWIAD_ODP nr u32, result u32 (C1_POWIAD_ZAMKNIETE, _KLIK) — the user closed the notification or clicked it
 * nr: the number of the side that started the file, 1..C1_PS_NR_MAKS. Everything from the zone is hostile: c1_ps_czytaj
 * checks every field (the VMM also the order). Pure functions: host test test_pliki_strefy.c, fuzzing
 * fuzz_pliki_strefy.c. */
#ifndef C1_PLIKI_STREFY_H
#define C1_PLIKI_STREFY_H

#include <stddef.h>
#include <stdint.h>

#include "c1_dokument.h"

#define C1_PS_PORT 3                 /* the VMM's port (1: control, 2: the browser's connections) */
#define C1_PS_BUFOR 65536u           /* each way: the credit the VMM announces */
#define C1_PS_NAGLOWEK 8
#define C1_PS_DANE_MAKS 65536u       /* bytes of one DANE frame */
#define C1_PS_NAZWA_MAKS 255         /* bytes of a name as the zone gives it (C1 makes it a name of C1: c1_dok_nazwa_popraw) */
#define C1_PS_NR_MAKS 0x7fffffffu
#define C1_PS_RAMKA_MAKS (C1_PS_NAGLOWEK + 4 + C1_PS_DANE_MAKS)
#define C1_PS_ROZMIAR_MAKS (1ull << 40) /* a larger size is told to C1 as this one (it is too big for Pliki anyway) */
#define C1_PS_CZEKA 4                /* files of one zone waiting for the user's answer or being moved (more: ODMOWA) */
#define C1_PS_ZOSTAWIONYCH 8         /* 0.28.5: and files the user left in the zone — C1 can still save them, from the panel
                                      * of the zone's frame, until the zone ends (more: the oldest one goes) */

enum { C1_PS_ZGLOS = 1, C1_PS_DANE = 2, C1_PS_BRAK = 3, C1_PS_ODEBRANY = 4, C1_PS_KOPIA = 5, C1_PS_KOPIA_TEKST = 6,
       C1_PS_WKLEJONE = 7, C1_PS_OKNO = 8, C1_PS_POWIAD = 9, C1_PS_POWIAD_KONIEC = 10 }; /* from the zone */
enum { C1_PS_WYSLIJ = 1, C1_PS_WYNIK = 2, C1_PS_PLIK = 3, C1_PS_BAJTY = 4, C1_PS_UPUSC = 5, C1_PS_WKLEJ = 6,
       C1_PS_WKLEJ_TEKST = 7, C1_PS_MIEJSCE = 8, C1_PS_OKNO_KONIEC = 9, C1_PS_POWIAD_ODP = 10 }; /* from C1 */
/* What the session does with a file from C1 (PLIK; DOK_DO_STREFY b, SKARB_DO_STREFY b, STREFA_DO_PLIK d): keeps it in
 * "Z C1" ("Wyślij do…"), opens it in a new tab ("Otwórz w…"), takes it as dropped on the window (0.11.0 step 4), gives it to
 * the program that asked for one (OKNO, 0.28.5). SKARB_DO_STREFY also ZAPISZ: nothing is sent, the program will save into it. */
enum { C1_PS_TRYB_WYSLIJ = 0, C1_PS_TRYB_OTWORZ = 1, C1_PS_TRYB_UPUSC = 2, C1_PS_TRYB_OKNO = 3, C1_PS_TRYB_MAKS = 3,
       C1_PS_TRYB_ZAPISZ = 4 };
/* A program's window of files (0.28.5, ADR 0105): what it wants, how it ended when nothing goes to the zone — the user
 * changed their mind; C1 does not show it (no click or key of the user in that window lately, another one is open): the
 * program shows its own. MIEJSCE: only STREFA_OKNO_ODP a. */
enum { C1_OKNO_OTWORZ = 1, C1_OKNO_ZAPISZ = 2 };
enum { C1_OKNO_ANULOWANE = 0, C1_OKNO_ODMOWA = 1, C1_OKNO_MIEJSCE = 2 };
/* 0.32.0 (ADR 0128): what the user did with a notification of the zone's program */
enum { C1_POWIAD_ZAMKNIETE = 0, C1_POWIAD_KLIK = 1 };
#define C1_PS_POZ_MAKS 16383u        /* UPUSC: x, y in the picture (a window's side is less: C1_POW_MAKS_BOK) */
/* WYNIK: saved in Pliki, left in the browser (the user's choice), no room, too big for Pliki, an error (also: the
 * zone broke the rules), refused (too many waiting). */
enum { C1_PS_W_ZAPISANY = 0, C1_PS_W_ZOSTAWIONY = 1, C1_PS_W_MIEJSCE = 2, C1_PS_W_ZA_DUZY = 3, C1_PS_W_BLAD = 4,
       C1_PS_W_ODMOWA = 5 };
#define C1_PS_W_MAKS 5

struct c1_ps_ramka {
    uint16_t typ;
    uint32_t nr;
    uint64_t rozmiar;          /* ZGLOS, PLIK; OKNO, MIEJSCE: 0 */
    uint32_t dodatek;          /* ZGLOS: dotyczy; PLIK: tryb (C1_PS_TRYB_*); OKNO: C1_OKNO_OTWORZ, _ZAPISZ; MIEJSCE: 0 */
    uint32_t x, y;             /* UPUSC (nr: how many files), KOPIA, WKLEJ (length, source) */
    uint32_t wynik;            /* WYNIK, ODEBRANY, OKNO_KONIEC, POWIAD_ODP */
    uint8_t nl;                /* ZGLOS, PLIK, OKNO, MIEJSCE: the name's length */
    char nazwa[C1_PS_NAZWA_MAKS + 1]; /* ZGLOS, PLIK: NUL-terminated (it may hold any bytes but NUL: c1_dok_nazwa_popraw) */
    const uint8_t *dane;       /* DANE, BAJTY, POWIAD: in the reader's buffer, valid until its next call */
    uint32_t dl;               /* DANE, BAJTY: how many */
};

/* The reader of one direction: frames from a stream given in parts. */
struct c1_ps_czytnik {
    uint8_t b[C1_PS_RAMKA_MAKS];
    uint32_t n;
    int od_strefy; /* 1: frames from the zone (ZGLOS, DANE, BRAK); 0: from C1 */
};

/* Takes bytes of `p` (n of them) until one whole frame: *uzyte = how many it took; returns 1 and the frame in *r, 0 (all
 * taken, no whole frame yet), or -1 (a frame against the rules: the stream is bad from here on). */
/* The layout of a frame of type `typ` in that direction: C1_PS_U_* (0: no such type). */
enum { C1_PS_U_NAZWA = 1 /* nr, size, dodatek, nl, name */, C1_PS_U_BAJTY, C1_PS_U_NR, C1_PS_U_WYNIK,
       C1_PS_U_TRZY /* nr, x, y: UPUSC, KOPIA, WKLEJ */ };
int c1_ps_uklad(uint16_t typ, int od_strefy);
int c1_ps_czytaj(struct c1_ps_czytnik *c, const uint8_t *p, size_t n, size_t *uzyte, struct c1_ps_ramka *r);
/* The frame `r` (its typ for that direction) into `b` (at least C1_PS_RAMKA_MAKS for DANE and BAJTY, else 8 + 17 + 255): its
 * length, 0 when it would break the rules (c1_ps_czytaj would refuse it). */
size_t c1_ps_zapisz(const struct c1_ps_ramka *r, int od_strefy, uint8_t *b, size_t maks);

#endif
