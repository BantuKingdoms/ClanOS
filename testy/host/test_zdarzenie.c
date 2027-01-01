/* Host unit tests for the input event protocol (c1_zdarzenie_sprawdz), ASan/UBSan build. */
#include <stdio.h>
#include <string.h>

#include "c1_zdarzenie.h"
#include "c1_test_host.h"

static struct c1_zdarzenie baza(uint8_t typ)
{
    struct c1_zdarzenie z;
    memset(&z, 0, sizeof z);
    z.wersja = C1_ZDARZENIE_WERSJA;
    z.typ = typ;
    z.dlugosc = sizeof z;
    return z;
}

static int ok(struct c1_zdarzenie z)
{
    struct c1_zdarzenie out;
    int r = c1_zdarzenie_sprawdz(&z, sizeof z, &out);
    return r == 0 && memcmp(&out, &z, sizeof z) == 0;
}

static int zle(struct c1_zdarzenie z)
{
    struct c1_zdarzenie out, zero;
    memset(&zero, 0, sizeof zero);
    return c1_zdarzenie_sprawdz(&z, sizeof z, &out) == -1 && memcmp(&out, &zero, sizeof out) == 0;
}

int main(void)
{
    struct c1_zdarzenie z, out;
    unsigned char duzy[64];

    /* poprawne */
    z = baza(C1_ZD_KLAWISZ); z.kod = 30; z.wartosc = 1; EXPECT(ok(z));
    z = baza(C1_ZD_KLAWISZ); z.kod = 0x160; z.wartosc = 2; EXPECT(ok(z));
    z = baza(C1_ZD_KLAWISZ); z.kod = C1_ZD_KOD_MAX; z.wartosc = 0; EXPECT(ok(z));
    z = baza(C1_ZD_RUCH); z.dx = 5; z.dy = -7; EXPECT(ok(z));
    z = baza(C1_ZD_RUCH); z.dx = C1_ZD_RUCH_MAX; z.dy = -C1_ZD_RUCH_MAX; EXPECT(ok(z));
    z = baza(C1_ZD_PRZYCISK); z.kod = 0x110; z.wartosc = 1; EXPECT(ok(z));
    z = baza(C1_ZD_PRZYCISK); z.kod = 0x117; z.wartosc = 0; EXPECT(ok(z));
    z = baza(C1_ZD_PRZEWIJANIE); z.kod = C1_ZD_KOLKO; z.dy = C1_ZD_ZABEK; EXPECT(ok(z));
    z = baza(C1_ZD_PRZEWIJANIE); z.kod = C1_ZD_TOUCHPAD; z.dx = -C1_ZD_PRZEWIN_MAX; z.dy = C1_ZD_PRZEWIN_MAX; EXPECT(ok(z));

    /* nagłówek */
    z = baza(C1_ZD_RUCH); z.dx = 1; z.wersja = 2; EXPECT(zle(z));
    z = baza(C1_ZD_RUCH); z.dx = 1; z.dlugosc = 15; EXPECT(zle(z));
    z = baza(C1_ZD_RUCH); z.dx = 1; z.zarezerwowane = 1; EXPECT(zle(z));
    z = baza(0); EXPECT(zle(z));
    z = baza(C1_ZD_TYP_MAX + 1); EXPECT(zle(z));
    z = baza(255); EXPECT(zle(z));

    /* klawisz */
    z = baza(C1_ZD_KLAWISZ); z.kod = 0; z.wartosc = 1; EXPECT(zle(z));
    z = baza(C1_ZD_KLAWISZ); z.kod = 0x110; z.wartosc = 1; EXPECT(zle(z)); /* przycisk myszy jako klawisz */
    z = baza(C1_ZD_KLAWISZ); z.kod = 0x300; z.wartosc = 1; EXPECT(zle(z));
    z = baza(C1_ZD_KLAWISZ); z.kod = 30; z.wartosc = 3; EXPECT(zle(z));
    z = baza(C1_ZD_KLAWISZ); z.kod = 30; z.wartosc = -1; EXPECT(zle(z));
    z = baza(C1_ZD_KLAWISZ); z.kod = 30; z.wartosc = 1; z.dx = 1; EXPECT(zle(z));

    /* ruch */
    z = baza(C1_ZD_RUCH); EXPECT(zle(z)); /* zerowy ruch */
    z = baza(C1_ZD_RUCH); z.dx = C1_ZD_RUCH_MAX + 1; EXPECT(zle(z));
    z = baza(C1_ZD_RUCH); z.dy = -C1_ZD_RUCH_MAX - 1; EXPECT(zle(z));
    z = baza(C1_ZD_RUCH); z.dx = 1; z.kod = 1; EXPECT(zle(z));
    z = baza(C1_ZD_RUCH); z.dx = 1; z.wartosc = 1; EXPECT(zle(z));

    /* przycisk */
    z = baza(C1_ZD_PRZYCISK); z.kod = 0x10f; z.wartosc = 1; EXPECT(zle(z));
    z = baza(C1_ZD_PRZYCISK); z.kod = 0x118; z.wartosc = 1; EXPECT(zle(z));
    z = baza(C1_ZD_PRZYCISK); z.kod = 0x110; z.wartosc = 2; EXPECT(zle(z));

    /* przewijanie (0.10.0 krok 4) */
    z = baza(C1_ZD_PRZEWIJANIE); z.kod = C1_ZD_KOLKO; EXPECT(zle(z)); /* zerowe */
    z = baza(C1_ZD_PRZEWIJANIE); z.dy = 1; EXPECT(zle(z));             /* bez źródła */
    z = baza(C1_ZD_PRZEWIJANIE); z.kod = 3; z.dy = 1; EXPECT(zle(z));
    z = baza(C1_ZD_PRZEWIJANIE); z.kod = C1_ZD_KOLKO; z.dy = C1_ZD_PRZEWIN_MAX + 1; EXPECT(zle(z));
    z = baza(C1_ZD_PRZEWIJANIE); z.kod = C1_ZD_KOLKO; z.dx = -C1_ZD_PRZEWIN_MAX - 1; EXPECT(zle(z));
    z = baza(C1_ZD_PRZEWIJANIE); z.kod = C1_ZD_KOLKO; z.dy = 1; z.wartosc = 1; EXPECT(zle(z));

    /* 0.30.0: gładzik — ruch w częściach piksela, stuknięcie, palce, szczypanie, gesty */
    z = baza(C1_ZD_RUCH); z.kod = C1_ZD_TOUCHPAD; z.dx = C1_ZD_RUCH_MAX * C1_ZD_CZESC; EXPECT(ok(z));
    z = baza(C1_ZD_RUCH); z.kod = C1_ZD_TOUCHPAD; z.dx = C1_ZD_RUCH_MAX * C1_ZD_CZESC + 1; EXPECT(zle(z));
    z = baza(C1_ZD_PRZYCISK); z.kod = 0x110; z.wartosc = 1; z.dx = C1_ZD_STUKNIECIE; EXPECT(ok(z));
    z.dx = 2; EXPECT(zle(z));
    z = baza(C1_ZD_PRZYCISK); z.kod = 0x110; z.dy = 1; EXPECT(zle(z));
    z = baza(C1_ZD_PALCE); EXPECT(zle(z)); /* puszczone bez prędkości */
    z.dy = C1_ZD_ROZPED_MAX; EXPECT(ok(z));
    z.dy = C1_ZD_ROZPED_MAX + 1; EXPECT(zle(z));
    z = baza(C1_ZD_PALCE); z.wartosc = C1_ZD_PALCE_MAX; EXPECT(ok(z));
    z.wartosc++; EXPECT(zle(z));
    z = baza(C1_ZD_PALCE); z.wartosc = 1; z.dx = 1; EXPECT(zle(z));
    z = baza(C1_ZD_PALCE); z.wartosc = 1; z.kod = 1; EXPECT(zle(z));
    z = baza(C1_ZD_SZCZYPANIE); z.kod = C1_ZD_SZCZYP_START; z.wartosc = C1_ZD_SKALA_JEDEN; EXPECT(ok(z));
    z.wartosc++; EXPECT(zle(z));
    z.kod = C1_ZD_SZCZYP_ZMIANA; EXPECT(ok(z));
    z.wartosc = C1_ZD_SKALA_MIN - 1; EXPECT(zle(z));
    z.wartosc = C1_ZD_SKALA_MAX; EXPECT(ok(z));
    z.wartosc = C1_ZD_SKALA_MAX + 1; EXPECT(zle(z));
    z = baza(C1_ZD_SZCZYPANIE); z.kod = C1_ZD_SZCZYP_KONIEC + 1; z.wartosc = C1_ZD_SKALA_JEDEN; EXPECT(zle(z));
    z = baza(C1_ZD_GEST); EXPECT(zle(z));
    z.kod = C1_ZD_GEST_PRAWO; EXPECT(ok(z));
    z.dx = 1; EXPECT(zle(z));
    z = baza(C1_ZD_GEST); z.kod = C1_ZD_GEST_PRAWO + 1; EXPECT(zle(z));

    /* 0.30.2: położenie wskaźnika (tablet maszyny wirtualnej) */
    z = baza(C1_ZD_POLOZENIE); EXPECT(ok(z)); /* lewy górny róg */
    z.dx = z.dy = C1_ZD_POLOZENIE_MAX; EXPECT(ok(z));
    z.dy = -1; EXPECT(zle(z));
    z = baza(C1_ZD_POLOZENIE); z.dx = -1; EXPECT(zle(z));
    z = baza(C1_ZD_POLOZENIE); z.kod = C1_ZD_TOUCHPAD; EXPECT(zle(z));
    z = baza(C1_ZD_POLOZENIE); z.wartosc = 1; EXPECT(zle(z));

    /* długość bufora: za krótki, za długi, NULL */
    z = baza(C1_ZD_RUCH); z.dx = 1;
    EXPECT(c1_zdarzenie_sprawdz(&z, sizeof z - 1, &out) == -1);
    memset(duzy, 0, sizeof duzy);
    memcpy(duzy, &z, sizeof z);
    EXPECT(c1_zdarzenie_sprawdz(duzy, sizeof duzy, &out) == -1);
    EXPECT(c1_zdarzenie_sprawdz(duzy, 0, &out) == -1);
    EXPECT(c1_zdarzenie_sprawdz(NULL, sizeof z, &out) == -1);
    /* niewyrównany bufor */
    memcpy(duzy + 1, &z, sizeof z);
    EXPECT(c1_zdarzenie_sprawdz(duzy + 1, sizeof z, &out) == 0 && out.dx == 1);

    return C1_TEST_KONIEC("test_zdarzenie");
}
