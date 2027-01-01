/* C1 siec — EAPOL-Key frames (0.9.1 step 2). See eapol.h. */
#include "eapol.h"

#include <string.h>

#include "c1_sha1.h"

#define TYP_KLUCZ 3   /* EAPOL packet type: Key */
#define DESKRYPTOR_RSN 2
#define WERSJA_2 2    /* HMAC-SHA1-128, AES key wrap */
#define P_INFO 5      /* offsets from the start of the frame */
#define P_DL 7
#define P_LICZNIK 9
#define P_NONCE 17
#define P_IV 49
#define P_RSC 65
#define P_MIC 81
#define P_DL_DANYCH 97
#define P_DANE 99

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(p[0] << 8 | p[1]);
}

static uint64_t be64(const uint8_t *p)
{
    uint64_t v = 0;
    int i;
    for (i = 0; i < 8; i++)
        v = v << 8 | p[i];
    return v;
}

int c1_eapol_czytaj(const uint8_t *r, size_t n, struct c1_eapol *e)
{
    size_t cialo, dane;
    memset(e, 0, sizeof *e);
    if (n < P_DANE)
        return C1_EAPOL_KROTKA;
    if ((r[0] != 1 && r[0] != 2 && r[0] != 3) || r[1] != TYP_KLUCZ || r[4] != DESKRYPTOR_RSN)
        return C1_EAPOL_NIE_KLUCZ;
    cialo = be16(r + 2);
    dane = be16(r + P_DL_DANYCH);
    if (cialo < C1_EAPOL_KLUCZ || cialo > n - C1_EAPOL_NAGLOWEK || dane != cialo - C1_EAPOL_KLUCZ ||
        dane > C1_EAPOL_DANE_MAKS)
        return C1_EAPOL_KROTKA;
    e->info = be16(r + P_INFO);
    if ((e->info & C1_KI_WERSJA) != WERSJA_2 || (e->info & ~C1_KI_ZNANE) != 0)
        return C1_EAPOL_ZLE_BITY;
    e->dl_klucza = be16(r + P_DL);
    e->licznik = be64(r + P_LICZNIK);
    memcpy(e->nonce, r + P_NONCE, 32);
    memcpy(e->rsc, r + P_RSC, 8);
    memcpy(e->mic, r + P_MIC, 16);
    e->dane = r + P_DANE;
    e->dl_danych = dane;
    return 0;
}

int c1_eapol_mic_dobry(const uint8_t *r, size_t n, const uint8_t kck[16])
{
    uint8_t kopia[C1_EAPOL_MAKS], mic[C1_SHA1_DL], roznica = 0;
    size_t dl;
    int i;
    if (n < P_DANE || (dl = C1_EAPOL_NAGLOWEK + (size_t)be16(r + 2)) > n || dl > sizeof kopia)
        return 0;
    memcpy(kopia, r, dl);
    memset(kopia + P_MIC, 0, 16);
    c1_hmac_sha1(kck, 16, kopia, dl, mic);
    for (i = 0; i < 16; i++)
        roznica |= (uint8_t)(mic[i] ^ r[P_MIC + i]);
    c1_wymaz(mic, sizeof mic);
    return roznica == 0;
}

size_t c1_eapol_buduj(uint8_t *r, size_t maks, uint16_t info, uint64_t licznik, const uint8_t *nonce,
                      const uint8_t *dane, size_t dl_danych, const uint8_t kck[16])
{
    size_t n = P_DANE + dl_danych;
    uint8_t mic[C1_SHA1_DL];
    int i;
    if (n > maks || dl_danych > C1_EAPOL_DANE_MAKS)
        return 0;
    memset(r, 0, P_DANE);
    r[0] = 1; /* 802.1X-2001: what every router takes */
    r[1] = TYP_KLUCZ;
    r[2] = (uint8_t)((n - C1_EAPOL_NAGLOWEK) >> 8);
    r[3] = (uint8_t)(n - C1_EAPOL_NAGLOWEK);
    r[4] = DESKRYPTOR_RSN;
    r[P_INFO] = (uint8_t)(info >> 8);
    r[P_INFO + 1] = (uint8_t)info;
    for (i = 0; i < 8; i++)
        r[P_LICZNIK + i] = (uint8_t)(licznik >> (56 - 8 * i));
    if (nonce != NULL)
        memcpy(r + P_NONCE, nonce, 32);
    r[P_DL_DANYCH] = (uint8_t)(dl_danych >> 8);
    r[P_DL_DANYCH + 1] = (uint8_t)dl_danych;
    if (dl_danych > 0)
        memcpy(r + P_DANE, dane, dl_danych);
    if (info & C1_KI_MIC) {
        c1_hmac_sha1(kck, 16, r, n, mic);
        memcpy(r + P_MIC, mic, 16);
        c1_wymaz(mic, sizeof mic);
    }
    return n;
}

/* Is the rest d[p..n) padding: 0xdd, then only zeros (12.7.2: key data is padded to a multiple of 8)? */
static int wypelnienie(const uint8_t *d, size_t p, size_t n)
{
    if (d[p] != 0xdd)
        return 0;
    for (p++; p < n; p++)
        if (d[p] != 0)
            return 0;
    return 1;
}

/* A key data encapsulation of OUI 00-0F-AC (12.7.2, table 12-9): its data type and `dl` bytes after it. 0, or
 * C1_EAPOL_ZLE_DANE. */
static int kde(struct c1_kde *k, uint8_t typ, const uint8_t *d, size_t dl)
{
    if (typ == 1) { /* GTK: the key id and Tx, a reserved byte, the key */
        if (k->id_gtk != 0 || (dl != 2 + 16 && dl != 2 + 32) || (d[0] & 3) == 0)
            return C1_EAPOL_ZLE_DANE;
        k->id_gtk = d[0] & 3;
        k->dl_gtk = dl - 2;
        memcpy(k->gtk, d + 2, k->dl_gtk);
    } else if (typ == 9) { /* IGTK: the key id (2 bytes, little endian), its packet number, the key */
        if (k->id_igtk != 0 || dl != 2 + 6 + 16 || (d[0] != 4 && d[0] != 5) || d[1] != 0)
            return C1_EAPOL_ZLE_DANE;
        k->id_igtk = d[0];
        memcpy(k->ipn, d + 2, 6);
        memcpy(k->igtk, d + 8, 16);
    }
    return 0;
}

int c1_eapol_kde(const uint8_t *d, size_t n, struct c1_kde *k)
{
    static const uint8_t oui[3] = { 0x00, 0x0f, 0xac };
    size_t p = 0;
    memset(k, 0, sizeof *k);
    while (p < n) {
        size_t dl;
        if (d[p] == 0xdd && (n - p < 2 || d[p + 1] == 0)) {
            if (!wypelnienie(d, p, n))
                return C1_EAPOL_ZLE_DANE;
            break;
        }
        if (n - p < 2 || (dl = d[p + 1]) > n - p - 2)
            return C1_EAPOL_ZLE_DANE;
        if (d[p] == 48 && k->rsn == NULL) { /* the first RSN element; a second one is allowed and not used */
            k->rsn = d + p;
            k->dl_rsn = dl + 2;
        } else if (d[p] == 0xdd && dl >= 6 && memcmp(d + p + 2, oui, 3) == 0) {
            if (kde(k, d[p + 5], d + p + 6, dl - 4) != 0)
                return C1_EAPOL_ZLE_DANE;
        }
        p += 2 + dl;
    }
    return k->id_gtk != 0 ? 0 : C1_EAPOL_ZLE_DANE;
}
