/* C1 skarbiec — Blob Vault on a raw partition (ADR 0015; format 2: 0.8.2, ADR 0036).
 *
 * The partition holds a header (two copies) and a log of records. Every record (an object version or a deletion) is
 * encrypted and authenticated (XChaCha20-Poly1305, Monocypher) with the master key; its position, the vault id and
 * the generation of the place are bound in as associated data, so a record can be neither changed, moved, replayed
 * from an older use of the place nor mixed in from another vault. The master key is random; the header stores it
 * wrapped with a key derived from the password (Argon2id) or, without a password, with a key derived from public
 * header data (encrypted, but NOT protected against theft of the medium — the owner's decision).
 *   Format 2 (odcinki.c, spis.c; format 1 of 0.5.6–0.8.1 — two regions — is gone since 0.10.0): the log in SEGMENTS (odcinki) of up to 64 pieces of 1 MiB; a SPIS (the list of live objects
 *   and where they are) written now and then at the start of a segment; the header points to it and to the segments
 *   written after it (the tail). Opening reads the spis and the record headers of the tail only; compaction moves the
 *   live objects of one segment at a time, a few free segments are kept for it (not half the partition).
 * Order on disk: record → sync → header → sync.
 *
 * No file system, no dynamic allocation except the Argon2 work area. Everything read from the disk
 * is checked before use (fuzzing: testy/host/fuzz_magazyn.c). */
#ifndef C1_MAGAZYN_H
#define C1_MAGAZYN_H

#include <stddef.h>
#include <stdint.h>

#include "c1_indeks.h"

#define C1_MAG_BLOK 4096u
#define C1_MAG_MIN_BLOKOW 64u          /* 256 KiB: the smallest vault */
#define C1_MAG_MAKS_OBIEKTOW 262144    /* live objects (ADR 0036: 256 GiB of files in pieces of 1 MiB) */
#define C1_MAG_MAKS_ODCINKOW 32768     /* format 2: segments (of 64 MiB: 2 TiB; a larger partition — only that much) */
#define C1_MAG_OGON 128                /* format 2: segments of the tail (from the spis on), at most */
#define C1_MAG_MAKS_DANYCH (1u << 20)  /* one object: 1 MiB */
#define C1_MAG_NAZWA 32                /* bytes, UTF-8, zero padded */
#define C1_MAG_MAKS_HASLA 256          /* bytes */

enum c1_mag_wynik {
    C1_MAG_OK = 0,
    C1_MAG_PUSTY = 1,       /* sprawdz: all zeros — may be formatted */
    C1_MAG_OBCY = 2,        /* sprawdz: unknown data — never overwrite */
    C1_MAG_JEST = 3,        /* sprawdz: a C1 vault */
    C1_MAG_STARY = 4,       /* sprawdz: a vault of format 1 (0.5.6–0.8.1) — not opened since 0.10.0, never overwritten */
    C1_MAG_HASLO = -1,      /* wrong password (or a damaged key in the header) */
    C1_MAG_USZKODZONY = -2, /* a record or the header failed authentication / sanity checks */
    C1_MAG_PELNY = -3,
    C1_MAG_IO = -4,
    C1_MAG_ZA_DUZY = -5,
    C1_MAG_BRAK = -6,       /* no such object */
    C1_MAG_PAMIEC = -7,     /* Argon2 work area */
    C1_MAG_ARG = -8,        /* invalid argument */
};

/* Disk access: a file or a block device opened read-write; size in bytes. Callers may replace
 * the functions in tests (e.g. to simulate a crash). */
struct c1_mag_dysk {
    int fd;
    uint64_t bajty;
    int (*czytaj)(struct c1_mag_dysk *d, uint64_t blok, void *buf, uint32_t bloki);
    int (*zapisz)(struct c1_mag_dysk *d, uint64_t blok, const void *buf, uint32_t bloki);
    int (*synchronizuj)(struct c1_mag_dysk *d);
    void (*losowe)(void *buf, size_t n); /* getrandom */
};

struct c1_mag_wpis {
    uint16_t wlasciciel;        /* C1_PROFIL_* of the owning service/application */
    char nazwa[C1_MAG_NAZWA];
    uint64_t blok;              /* record start on the partition */
    uint32_t bloki, dlugosc;
};

/* Format 2: a segment of the tail — its number, blocks written in it, the generation of this use of it. */
struct c1_mag_ogniwo {
    uint32_t odcinek, koniec;
    uint64_t gen;
};

struct c1_magazyn {
    struct c1_mag_dysk *d;
    uint32_t format;            /* 2 (0: closed) */
    uint8_t klucz[32], uuid[16];
    int bez_klucza;             /* 0.31.0: the key was wiped for the time of sleep — nothing is read or written */
    uint64_t generacja;
    uint64_t na_dysku;          /* 0.13.0 step 2: the last generation of the header written and synced (epoka.c) */
    uint32_t haslo, argon_kib, argon_przejscia;
    uint8_t sol[16], owiniety[32 + 24 + 16]; /* wrapped key as in the header */
    int n_wpisow, maks_wpisow;  /* maks: what the partition can hold (an object takes a block); the index fits it */
    uint64_t zywe;              /* blocks of the live records (the rest of the log is old versions) */
    /* the segments (ADR 0036) */
    uint32_t odcinek, n_odcinkow, rezerwa; /* blocks per segment; segments; segments kept free (not for data) */
    uint64_t licznik_gen;       /* the last generation given to a segment */
    uint32_t spis_bloki, spis_wpisow; /* the spis at the start of ogon[0] (0 blocks: a new vault, no spis yet) */
    uint32_t n_ogona;
    struct c1_mag_ogniwo ogon[C1_MAG_OGON]; /* ogon[0]: the segment of the spis; ogon[n_ogona - 1]: the head */
    uint64_t od_spisu;          /* blocks written after the spis */
    int32_t ofiara;             /* the segment being compacted, or -1 */
    int paczka;                 /* between c1_mag_paczka and c1_mag_paczka_koniec: writes do not commit by themselves */
    int do_zatwierdzenia;       /* records are on the disk that the header does not say yet */
    /* the tables below are cleared on open only for the segments the partition can have */
    uint32_t zywe_odc[C1_MAG_MAKS_ODCINKOW]; /* blocks of live objects in each segment */
    uint64_t gen_odc[C1_MAG_MAKS_ODCINKOW];  /* generation of each segment's records (0: none in use) */
    uint8_t w_ogonie[C1_MAG_MAKS_ODCINKOW];
    struct c1_idx idx;          /* (owner, name) → place in wpisy (0.8.1) */
    /* large and filled as needed: cleared on open only as far as the partition needs */
    struct c1_mag_wpis wpisy[C1_MAG_MAKS_OBIEKTOW];
    struct c1_idx_slot sloty[2 * C1_MAG_MAKS_OBIEKTOW];
};

/* Standard disk functions (pread/pwrite/fdatasync, getrandom) for `fd` of `bajty` bytes. */
void c1_mag_dysk_fd(struct c1_mag_dysk *d, int fd, uint64_t bajty);

/* Looks at the partition without a key: C1_MAG_PUSTY / C1_MAG_OBCY / C1_MAG_STARY / C1_MAG_JEST (*haslo = 1 when
 * a password is needed), or an error. */
int c1_mag_sprawdz(struct c1_mag_dysk *d, int *haslo);

/* Formats an EMPTY partition (c1_mag_sprawdz must say C1_MAG_PUSTY — checked again here). It needs at least 4
 * segments of 256 KiB (else C1_MAG_ARG). `haslo` = NULL: no password. `argon_kib`: Argon2id memory (also used later;
 * ≥ 64). */
int c1_mag_utworz(struct c1_magazyn *m, struct c1_mag_dysk *d, const char *haslo, uint32_t argon_kib);

/* Opens a vault and reads its index: the spis and the record headers of the tail (the data of an object is
 * authenticated when it is read). */
int c1_mag_otworz(struct c1_magazyn *m, struct c1_mag_dysk *d, const char *haslo);

/* Writes a new version of object (wlasciciel, nazwa); the old one stops being visible. */
int c1_mag_zapisz(struct c1_magazyn *m, uint16_t wlasciciel, const char *nazwa, const void *dane, uint32_t dlugosc);
/* Reads the newest version into `buf` (up to `maks` bytes); *dlugosc = its size. */
int c1_mag_czytaj(struct c1_magazyn *m, uint16_t wlasciciel, const char *nazwa, void *buf, uint32_t maks,
                  uint32_t *dlugosc);
int c1_mag_usun(struct c1_magazyn *m, uint16_t wlasciciel, const char *nazwa);

/* 0.26.0 (ADR 0097 pkt 8): the writes and deletions between these two are committed together — one sync and one header
 * for all of them instead of one each. They are read back at once, but they are kept only once c1_mag_paczka_koniec
 * says C1_MAG_OK: a power cut before it leaves the vault as some commit in between left it (a new head and compaction
 * commit what came before them), always a beginning of the batch in its order, never a part of a record. */
void c1_mag_paczka(struct c1_magazyn *m);
int c1_mag_paczka_koniec(struct c1_magazyn *m);

/* Sets, changes (`nowe` != NULL) or removes (`nowe` == NULL) the password: only the wrapped key
 * in the header changes. */
int c1_mag_zmien_haslo(struct c1_magazyn *m, const char *nowe);
/* Checks `haslo` (NULL = no password) against the open vault without changing anything (Argon2id). */
int c1_mag_sprawdz_haslo(struct c1_magazyn *m, const char *haslo);

/* 0.31.0 (ADR 0121): the computer goes to sleep — the master key of an open vault with a password leaves the memory
 * (C1_MAG_ARG: no password, or writes not committed); until c1_mag_przywroc_klucz takes it out of the header's wrapped key
 * again with the right password, reading and writing fail with C1_MAG_HASLO. The index (names, places) stays. */
int c1_mag_zapomnij_klucz(struct c1_magazyn *m);
int c1_mag_przywroc_klucz(struct c1_magazyn *m, const char *haslo);

/* Compaction (ADR 0036): the live objects of the segment with the least of them move to the head, and the segment is
 * free again; worth doing when fewer than `rezerwa` + 2 segments are free and one would give a quarter of a segment
 * (c1_mag_kompaktowac: 1), urgent when at most `rezerwa` + 1 are free (2: a write would soon have to compact a whole
 * segment itself — skarbiec then takes a step between requests, not only in a quiet moment); 0: not needed.
 * c1_mag_kompaktuj_krok moves at most `maks_blokow` blocks (between requests of clients) — 1: more to do, 0: done. */
int c1_mag_kompaktowac(const struct c1_magazyn *m);
int c1_mag_kompaktuj_krok(struct c1_magazyn *m, uint32_t maks_blokow);
/* Growing (0.8.1 step 3, ADR 0033): the partition under the vault is now `bajty` long (nadzorca grew it after the
 * user's gesture) and the vault takes all of it: new free segments, only the header changes (both slots). A power
 * cut at any point leaves a vault that opens — with the old size or the new one. C1_MAG_OK also when the partition
 * is not larger. */
int c1_mag_powieksz(struct c1_magazyn *m, uint64_t bajty);
/* Room for new data: bytes not taken by live objects (a new record also needs its header: ~136 B), and the room for
 * data: the segments without the free ones kept for compaction and the spis (3 %, at least 2). */
uint64_t c1_mag_wolne(const struct c1_magazyn *m);
uint64_t c1_mag_pojemnosc(const struct c1_magazyn *m);

/* Forgets the key (memory wiped). */
void c1_mag_zamknij(struct c1_magazyn *m);

const char *c1_mag_opis(int wynik);

#endif
