/* Host test of the sessions of the zones as nadzorca keeps them in skarbiec (0.10.0 step 5, src/nadzorca/sesje.c): the
 * defaults of the rows, saving and reading back, every field read back checked (a bad one keeps the default), a zone of
 * a later version skipped, a zone without a session (the test zone) never renamed, a broken object — nothing changes;
 * 0.10.9 step 6: the switch of fast graphics (defaults D5: Ogólna on), the format C1Z2 and the old C1Z1 read. */
#include <string.h>

#include "c1_bytes.h"
#include "c1_test_host.h"
#include "sesje.h"

/* The zones with settings: Ogólna, Bank, Prywatna, the test application, Discord, LibreOffice, Spotify */
#define WPISOW 7

int main(void)
{
    static struct sesja s[C1_STREFY_MAKS + 1], r[C1_STREFY_MAKS + 1];
    static uint8_t b[SESJE_MAKS_BAJTOW];
    size_t n;
    sesje_domyslne(s);
    EXPECT(strcmp(s[C1_STREFA_OGOLNA].nazwa, "Ogólna") == 0 && s[C1_STREFA_OGOLNA].trwalosc == C1_STALA);
    EXPECT(s[C1_STREFA_PRYWATNA].trwalosc == C1_JEDNORAZOWA && s[C1_STREFA_PROBNA].nazwa[0] == '\0');
    EXPECT(s[C1_STREFA_OGOLNA].grafika == 1 && s[C1_STREFA_BANK].grafika == 0 && s[C1_STREFA_PRYWATNA].grafika == 0);
    EXPECT(!s[C1_STREFA_OGOLNA].mikrofon && !s[C1_STREFA_BANK].mikrofon && !s[C1_STREFA_PRYWATNA].mikrofon); /* 0.13.5: D1 A */
    EXPECT(s[C1_STREFA_DISCORD].mikrofon && !s[C1_STREFA_APLIKACJA_PROBNA].mikrofon); /* 0.14.0 step 4: D5 — row's mic */
    /* saved and read back: only the zones with a session */
    s[C1_STREFA_BANK].trwalosc = C1_JEDNORAZOWA;
    s[C1_STREFA_BANK].grafika = 1, s[C1_STREFA_OGOLNA].grafika = 0;
    EXPECT(!s[C1_STREFA_OGOLNA].pytaj); /* 0.28.5 (ADR 0104): downloads at once — no bit, an older C1 reads the entry */
    s[C1_STREFA_OGOLNA].pytaj = 1;
    s[C1_STREFA_OGOLNA].mikrofon = 1; /* 0.13.5 step 2: the switch "Mikrofon" — a bit of the same field */
    memcpy(s[C1_STREFA_BANK].nazwa, "Urz\xc4\x99" "dy", 7);
    /* 0.14.0 step 2b: an application from the Sklep has settings too (Ustawienia → Aplikacje), without a name */
    EXPECT(sesja_jest(C1_STREFA_APLIKACJA_PROBNA) && sesja_jest(C1_STREFA_DISCORD) && !sesja_jest(C1_STREFA_PROBNA) &&
           !sesja_jest(C1_STREFA_POBIERANIE));
    s[C1_STREFA_APLIKACJA_PROBNA].trwalosc = C1_STALA, s[C1_STREFA_APLIKACJA_PROBNA].grafika = 1;
    n = sesje_zapisz(s, b, sizeof b);
    EXPECT(n == 8 + WPISOW * SESJE_WPIS && c1_read32(b + 4) == WPISOW && memcmp(b, "K1Z2", 4) == 0);
    sesje_domyslne(r);
    EXPECT(sesje_czytaj(b, n, r) == WPISOW && memcmp(r, s, sizeof r) == 0 && r[C1_STREFA_OGOLNA].mikrofon &&
           c1_read32(b + 8 + 8) == (SESJA_MIKROFON | SESJA_POBRANE_PYTAJ) && r[C1_STREFA_OGOLNA].pytaj && !r[C1_STREFA_BANK].pytaj && r[C1_STREFA_APLIKACJA_PROBNA].trwalosc == C1_STALA &&
           r[C1_STREFA_APLIKACJA_PROBNA].nazwa[0] == '\0');
    /* a bad field keeps its default; a zone of a later version and the test zone are skipped */
    c1_write32(b + 8 + SESJE_WPIS + 4, 7);            /* Bank: neither STALA nor JEDNORAZOWA */
    c1_write32(b + 8 + SESJE_WPIS + 8, 9);            /* …and a switch C1 does not know (8): the switches keep the defaults */
    memcpy(b + 8 + 2 * SESJE_WPIS + 12, " x", 2); /* Prywatna: a name with a space in front */
    sesje_domyslne(r);
    EXPECT(sesje_czytaj(b, n, r) == WPISOW && r[C1_STREFA_BANK].trwalosc == C1_STALA && r[C1_STREFA_BANK].grafika == 0 &&
           r[C1_STREFA_OGOLNA].grafika == 0 && strcmp(r[C1_STREFA_BANK].nazwa, "Urz\xc4\x99" "dy") == 0 &&
           strcmp(r[C1_STREFA_PRYWATNA].nazwa, "Prywatna") == 0);
    c1_write32(b + 8, C1_STREFY_MAKS + 1);            /* Ogólna's entry: a zone C1 does not know */
    c1_write32(b + 8 + SESJE_WPIS, C1_STREFA_PROBNA); /* the test zone: no session */
    sesje_domyslne(r);
    EXPECT(sesje_czytaj(b, n, r) == WPISOW - 2 && r[C1_STREFA_PROBNA].nazwa[0] == '\0' &&
           strcmp(r[C1_STREFA_OGOLNA].nazwa, "Ogólna") == 0);
    /* the old format (C1Z1, until 0.10.7): read, the switches keep the defaults */
    {
        static uint8_t z1[8 + SESJE_WPIS_Z1];
        memcpy(z1, "K1Z1", 4), c1_write32(z1 + 4, 1);
        c1_write32(z1 + 8, C1_STREFA_OGOLNA), c1_write32(z1 + 12, C1_JEDNORAZOWA), memcpy(z1 + 16, "Dom", 3);
        sesje_domyslne(r);
        EXPECT(sesje_czytaj(z1, sizeof z1, r) == 1 && r[C1_STREFA_OGOLNA].trwalosc == C1_JEDNORAZOWA &&
               r[C1_STREFA_OGOLNA].grafika == 1 && strcmp(r[C1_STREFA_OGOLNA].nazwa, "Dom") == 0);
        EXPECT(sesje_czytaj(z1, sizeof z1 - 1, r) == -1);
    }
    /* a broken object: nothing changes */
    sesje_domyslne(r);
    memcpy(s, r, sizeof s);
    EXPECT(sesje_czytaj(b, n - 1, r) == -1 && sesje_czytaj(b, 7, r) == -1 && memcmp(r, s, sizeof r) == 0);
    b[0] = 'X';
    EXPECT(sesje_czytaj(b, n, r) == -1);
    memcpy(b, "K1Z2", 4);
    c1_write32(b + 4, 65);
    EXPECT(sesje_czytaj(b, n, r) == -1 && memcmp(r, s, sizeof r) == 0);
    EXPECT(sesje_zapisz(s, b, 7) == 0 && sesje_zapisz(s, b, 8 + SESJE_WPIS) == 8 + SESJE_WPIS); /* what fits */
    return C1_TEST_KONIEC("test_sesje");
}
