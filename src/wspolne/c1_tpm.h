/* C1 — the TPM (0.13.0 step 2, ADR 0057): the frames C1 sends to a TPM 2.0 and the record C1 keeps in it. Pure
 * functions (host test test_tpm, fuzzing fuzz_tpm); only nadzorca talks to the TPM (src/nadzorca/tpm.c, /dev/tpm0 opened
 * for a moment, nobody else gets the node — niezmiennik 7). No TSS, no tpm2-tools: four commands in one table
 * (C1_TPM_POLECENIA), each with a password session of the empty password (TPM_RS_PW), and a parser of their replies that
 * accepts only the exact shape of a reply to that command (a TPM is foreign code in a chip — its bytes are checked like
 * any other data from outside).
 *
 * The record (one NV index C1_TPM_INDEKS of C1_TPM_REKORD bytes, our own little-endian layout):
 *    0 "K1T1"   4 the generation (u32, 0..C1_GEN_MAKS)   8 zeros (8 B)
 *   16 C1_TPM_DANE vaults of 16 B each: the vault's id (8 B: the first bytes of its uuid; zeros: an empty place),
 *      the generation of its header at the last first write (u64; bit 63: rolled back, waiting for the owner's decision)
 *
 * The generation of C1 (C1_GENERACJA): a number raised only when a release fixes a hole that older versions have and
 * that must not come back (a table below; it goes into the SBAT section of c1.efi too — scripts/zbuduj-c1efi.sh).
 * A C1 whose generation is lower than the one in the TPM is "an older version" and does not open the data (the owner's
 * decision 2026-11-26: the data blocked). */
#ifndef C1_TPM_H
#define C1_TPM_H

#include <stddef.h>
#include <stdint.h>

/* The generations of C1 (newest last; never change a line, only add):
 *   1  0.13.0  the first with the generation in the TPM */
#define C1_GENERACJA 1
#define C1_GEN_MAKS 1000

#define C1_TPM_INDEKS 0x01004B31u /* "C1" in the owner's range of NV indices (TCG: 0x01000000–0x013FFFFF) */
#define C1_TPM_REKORD 64u
#define C1_TPM_DANE 3            /* vaults remembered (the disk, a stick or two) */
#define C1_TPM_COFNIETE (1ull << 63)
/* TPMA_NV: written and read with the index's own (empty) password, no dictionary-attack lockout (TPM 2.0 part 2, 13.4) */
#define C1_TPM_ATR_AUTHWRITE (1u << 2)
#define C1_TPM_ATR_AUTHREAD (1u << 18)
#define C1_TPM_ATR_NO_DA (1u << 25)
#define C1_TPM_ATR_WRITTEN (1u << 29)
#define C1_TPM_ATRYBUTY (C1_TPM_ATR_AUTHWRITE | C1_TPM_ATR_AUTHREAD | C1_TPM_ATR_NO_DA)
#define C1_TPM_RAMKA 128u /* the longest command (PISZ: 99 B) and reply C1 handles */

enum c1_tpm_polecenie { C1_TPM_PUBLICZNY, C1_TPM_ZALOZ, C1_TPM_CZYTAJ, C1_TPM_PISZ, C1_TPM_POLECEN };

/* Response codes C1 tells apart (c1_tpm_rc: without the number of the handle / parameter / session). */
#define C1_TPM_RC_OK 0x000u
#define C1_TPM_RC_HANDLE 0x08Bu         /* NV_ReadPublic: no such index */
#define C1_TPM_RC_BAD_AUTH 0x0A2u       /* the owner's password is not empty (another system set it) */
#define C1_TPM_RC_AUTH_FAIL 0x08Eu
#define C1_TPM_RC_NV_DEFINED 0x14Cu
#define C1_TPM_RC_NV_UNINITIALIZED 0x14Au
#define C1_TPM_RC_NV_SPACE 0x14Bu
#define C1_TPM_RC_RETRY 0x922u          /* warnings: try again a moment later */
#define C1_TPM_RC_YIELDED 0x908u
#define C1_TPM_RC_TESTING 0x90Au

struct c1_tpm_odpowiedz {
    uint32_t rc;            /* as the TPM sent it */
    /* PUBLICZNY */
    uint32_t indeks, atrybuty;
    uint16_t alg, rozmiar, polityka;
    /* CZYTAJ */
    uint8_t dane[C1_TPM_REKORD];
};

struct c1_tpm_dane {
    uint8_t id[8];
    uint64_t gen; /* with C1_TPM_COFNIETE */
};

struct c1_tpm_rekord {
    uint32_t generacja;
    struct c1_tpm_dane dane[C1_TPM_DANE]; /* the most recently used first */
};

/* The command `p` into `b` (dane: the record for PISZ, else NULL): its length, or 0 (b too small). */
size_t c1_tpm_polecenie(enum c1_tpm_polecenie p, const uint8_t dane[C1_TPM_REKORD], uint8_t *b, size_t maks);
/* The reply to `p`: 0 and *o filled (o->rc != 0: only the code — the reply was a bare error), -1: not a reply to it. */
int c1_tpm_odpowiedz(enum c1_tpm_polecenie p, const uint8_t *b, size_t n, struct c1_tpm_odpowiedz *o);
uint32_t c1_tpm_rc(uint32_t rc);
/* 1: the index is exactly the one C1 defines (attributes, SHA-256, no policy, size). */
int c1_tpm_indeks_nasz(const struct c1_tpm_odpowiedz *o);

/* The record: 0 / -1 (anything not as described above). */
int c1_tpm_rekord_czytaj(const uint8_t b[C1_TPM_REKORD], struct c1_tpm_rekord *r);
void c1_tpm_rekord_zbuduj(const struct c1_tpm_rekord *r, uint8_t b[C1_TPM_REKORD]);

/* The vault `id` opened with its header's generation `gen`: */
enum c1_tpm_ocena {
    C1_TPM_NOWE,     /* the TPM does not know it (a new vault, a stick from another computer) */
    C1_TPM_ZGODNE,   /* not older than the TPM remembers */
    C1_TPM_COFNIETE_DANE, /* older, or rolled back earlier and still waiting for the owner */
};
enum c1_tpm_ocena c1_tpm_ocen(const struct c1_tpm_rekord *r, const uint8_t id[8], uint64_t gen);
/* After the first write of a session (or "To moje dane": zawsze = 1): the vault's generation is `gen` — 1 when the record
 * changed (write it to the TPM), 0 when not (a rolled-back vault stays marked unless zawsze). */
int c1_tpm_zapamietaj(struct c1_tpm_rekord *r, const uint8_t id[8], uint64_t gen, int zawsze);
/* Marks the vault rolled back (1: the record changed). */
int c1_tpm_oznacz_cofniete(struct c1_tpm_rekord *r, const uint8_t id[8]);

#endif
