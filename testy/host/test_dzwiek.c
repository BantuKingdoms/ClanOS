/* C1 — host test: sound (src/wspolne/c1_dzwiek.c, c1_kom_dzwiek.c; 0.12.0 step 1, ADR 0054). The service's count of a
 * client's ring (never more than the ring, the copy wraps at its end; 0.12.3: frames of every format), the sample
 * "Odtwórz próbę" (its notes, its length, its loudest sample) and the messages of sound: what is
 * valid passes, every field out of its range and every message in the wrong direction is refused. Step 2: the volume keys,
 * the names of a headphone jack, the record gui remembers (D5) and the pill's message. Mixing, the volume, the limiter
 * and the dither (0.12.3): test_dzw_tor. */
#include <stdlib.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "c1_dzw_tor.h"
#include "c1_dzwiek.h"
#include "c1_komunikat.h"
#include "c1_test_host.h"
#include "c1_uslugi.h"

#define K(t, a, b, c, d, e) c1_komunikat_nowy(t, 0, a, b, c, d, e)

static int ok(struct c1_komunikat k, enum c1_kanal_kierunek kier)
{
    struct c1_komunikat w;
    return c1_komunikat_sprawdz(&k, sizeof k, kier, &w) == 0 && memcmp(&k, &w, sizeof k) == 0;
}

static void pierscien(void)
{
    static int16_t pamiec[C1_DZW_PIERSCIEN * C1_DZW_KANALY], cel[C1_DZW_PIERSCIEN * C1_DZW_KANALY];
    struct c1_dzw_pierscien p = { C1_DZW_PIERSCIEN, 0, 0 };
    for (uint32_t i = 0; i < C1_DZW_PIERSCIEN * C1_DZW_KANALY; i++)
        pamiec[i] = (int16_t)i;
    EXPECT(c1_dzw_zapisano(&p, 0) == -1);                     /* nothing is not a write */
    EXPECT(c1_dzw_zapisano(&p, C1_DZW_PIERSCIEN + 1) == -1);  /* more than the ring */
    EXPECT(c1_dzw_zapisano(&p, C1_DZW_PIERSCIEN) == 0 && c1_dzw_czeka(&p) == C1_DZW_PIERSCIEN);
    EXPECT(c1_dzw_zapisano(&p, 1) == -1);                     /* full: nothing more */
    EXPECT(c1_dzw_pobierz(&p, (const uint8_t *)pamiec, C1_DZW_RAMKA_BAJTY, (uint8_t *)cel, 100) == 100 && cel[0] == 0 && cel[199] == 199 && c1_dzw_czeka(&p) ==
           C1_DZW_PIERSCIEN - 100);
    EXPECT(c1_dzw_zapisano(&p, 100) == 0 && c1_dzw_zapisano(&p, 1) == -1);
    /* the copy wraps at the ring's end: frames 100..N-1, then 0..99 again */
    EXPECT(c1_dzw_pobierz(&p, (const uint8_t *)pamiec, C1_DZW_RAMKA_BAJTY, (uint8_t *)cel, C1_DZW_PIERSCIEN) == C1_DZW_PIERSCIEN);
    EXPECT(cel[0] == 200 && cel[2 * (C1_DZW_PIERSCIEN - 100) - 1] == (int16_t)(2 * C1_DZW_PIERSCIEN - 1) &&
           cel[2 * (C1_DZW_PIERSCIEN - 100)] == 0 && cel[2 * C1_DZW_PIERSCIEN - 1] == 199);
    EXPECT(c1_dzw_czeka(&p) == 0 && c1_dzw_pobierz(&p, (const uint8_t *)pamiec, C1_DZW_RAMKA_BAJTY, (uint8_t *)cel, 10) == 0);
    /* the counters wrap at 2^32 without losing count */
    p.zapisane = p.pobrane = 0xffffff00u;
    EXPECT(c1_dzw_zapisano(&p, 1000) == 0 && c1_dzw_czeka(&p) == 1000 && c1_dzw_pobierz(&p, (const uint8_t *)pamiec, C1_DZW_RAMKA_BAJTY, (uint8_t *)cel, 2000) == 1000);
    EXPECT(c1_dzw_czeka(&p) == 0 && c1_dzw_zapisano(&p, C1_DZW_PIERSCIEN) == 0);
    /* 0.12.3: the formats — a frame of F32 is 8 bytes, the copy wraps in whole frames of it */
    EXPECT(c1_dzw_ramka_bajty(C1_DZW_FORMAT_S16) == 4 && c1_dzw_ramka_bajty(C1_DZW_FORMAT_F32) == 8 &&
           c1_dzw_ramka_bajty(2) == 0 && c1_dzw_ramka_bajty(-1) == 0 && c1_dzw_format_nazwa(2) == NULL);
    EXPECT(c1_dzw_pierscien_bajty(C1_DZW_FORMAT_S16, 48000) == C1_DZW_PIERSCIEN_BAJTY &&
           c1_dzw_pierscien_bajty(C1_DZW_FORMAT_F32, 48000) == 2 * C1_DZW_PIERSCIEN_BAJTY && c1_dzw_pierscien_bajty(7, 48000) == 0);
    {
        static uint8_t f32[C1_DZW_PIERSCIEN * 8], cel8[C1_DZW_OKRES * 8];
        for (uint32_t i = 0; i < sizeof f32; i++)
            f32[i] = (uint8_t)(i / 8);
        p.zapisane = p.pobrane = C1_DZW_PIERSCIEN - 2; /* the last two frames, then the first two */
        EXPECT(c1_dzw_zapisano(&p, 4) == 0 && c1_dzw_pobierz(&p, f32, 8, cel8, C1_DZW_OKRES) == 4);
        EXPECT(cel8[0] == (uint8_t)(C1_DZW_PIERSCIEN - 2) && cel8[15] == (uint8_t)(C1_DZW_PIERSCIEN - 1) &&
               cel8[16] == 0 && cel8[31] == 1);
    }
}

/* 0.30.0 (ADR 0118): the rates a stream and the card may have — the ring always about a third of a second, the period
 * about 21 ms, a whole number of periods in a ring; anything else is no rate. */
static void czestotliwosci(void)
{
#define HZ(hz, okres, pierscien) hz,
    static const int c[] = { C1_DZW_CZESTOTLIWOSCI(HZ) };
#undef HZ
    static uint8_t pamiec[C1_DZW_PIERSCIEN_MAKS * 8], cel[16 * 8];
    struct c1_dzw_pierscien p;
    uint32_t bity = 0;
    for (size_t i = 0; i < sizeof c / sizeof c[0]; i++) {
        uint32_t okres = c1_dzw_okres(c[i]), ramki = c1_dzw_pierscien_ramek(c[i]);
        EXPECT(c1_dzw_czestotliwosc(c[i]) && okres <= C1_DZW_OKRES_MAKS && ramki <= C1_DZW_PIERSCIEN_MAKS);
        EXPECT(ramki % okres == 0 && okres * 1000.0 / c[i] > 20 && okres * 1000.0 / c[i] < 24);
        EXPECT(ramki * 1000.0 / c[i] > 330 && ramki * 1000.0 / c[i] < 380);
        EXPECT(c1_dzw_pierscien_bajty(C1_DZW_FORMAT_F32, c[i]) == (size_t)ramki * 8);
        EXPECT((bity & c1_dzw_czest_bit(c[i])) == 0 && c1_dzw_czest_bit(c[i]) != 0);
        bity |= c1_dzw_czest_bit(c[i]);
        c1_dzw_pierscien_start(&p, c[i]);
        EXPECT(c1_dzw_zapisano(&p, ramki) == 0 && c1_dzw_zapisano(&p, 1) == -1 && c1_dzw_czeka(&p) == ramki);
        memcpy(pamiec, &i, sizeof i); /* the copy wraps at this ring's end, not at another's */
        memcpy(pamiec + (size_t)(ramki - 1) * 8, "koniec..", 8);
        p.pobrane = ramki - 1, p.zapisane = ramki + 1;
        EXPECT(c1_dzw_pobierz(&p, pamiec, 8, cel, 16) == 2 && memcmp(cel, "koniec..", 8) == 0 &&
               memcmp(cel + 8, &i, sizeof i) == 0);
    }
    EXPECT(!c1_dzw_czestotliwosc(0) && !c1_dzw_czestotliwosc(44100) && !c1_dzw_czestotliwosc(-48000) &&
           !c1_dzw_czestotliwosc(384000) && c1_dzw_pierscien_bajty(C1_DZW_FORMAT_F32, 44100) == 0 &&
           c1_dzw_czest_bit(44100) == 0);
    EXPECT(c1_dzw_klient_wysoka(C1_DZW_KLIENT_MUZYKA) && !c1_dzw_klient_wysoka(C1_DZW_KLIENT_GUI) && !c1_dzw_klient_wysoka(0) &&
           !c1_dzw_klient_wysoka(C1_DZW_KLIENCI_MAKS + 1));
}

/* Which rate the card gets, and what Muzyka says about it */
static void karta_hz(void)
{
    const int g = C1_DZW_WYJSCIE_GLOSNIKI, s = C1_DZW_WYJSCIE_SLUCHAWKI;
    const uint32_t b96 = c1_dzw_czest_bit(96000), b192 = c1_dzw_czest_bit(192000), b88 = c1_dzw_czest_bit(88200);
    int p;
    EXPECT(c1_dzw_karta_hz(96000, 48000, s, 0, 0, &p) == 96000 && p == C1_DZW_HZ_PELNA);
    EXPECT(c1_dzw_karta_hz(192000, 48000, s, 0, 0, &p) == 192000 && p == C1_DZW_HZ_PELNA);
    EXPECT(c1_dzw_karta_hz(176400, 192000, s, 0, 0, &p) == 176400 && p == C1_DZW_HZ_PELNA);
    EXPECT(c1_dzw_karta_hz(96000, 48000, g, 0, 0, &p) == 48000 && p == C1_DZW_HZ_GLOSNIKI);
    EXPECT(c1_dzw_karta_hz(96000, 96000, g, 1, 0, &p) == 48000 && p == C1_DZW_HZ_GLOSNIKI); /* unplugged while it plays */
    EXPECT(c1_dzw_karta_hz(96000, 48000, s, 1, 0, &p) == 48000 && p == C1_DZW_HZ_EFEKTY);
    EXPECT(c1_dzw_karta_hz(192000, 48000, s, 0, b192, &p) == 96000 && p == C1_DZW_HZ_KARTA); /* half of it */
    EXPECT(c1_dzw_karta_hz(192000, 48000, s, 0, b192 | b96, &p) == 48000 && p == C1_DZW_HZ_KARTA);
    EXPECT(c1_dzw_karta_hz(88200, 48000, s, 0, b88, &p) == 48000 && p == C1_DZW_HZ_KARTA);
    EXPECT(c1_dzw_karta_hz(48000, 96000, s, 0, 0, &p) == 48000 && p == C1_DZW_HZ_PELNA); /* a new song at 48 kHz */
    EXPECT(c1_dzw_karta_hz(0, 96000, s, 0, 0, &p) == 96000 && p == C1_DZW_HZ_PELNA); /* between songs: it stays */
    EXPECT(c1_dzw_karta_hz(0, 96000, s, 0, b96, &p) == 48000 && c1_dzw_karta_hz(0, 96000, g, 0, 0, &p) == 48000 &&
           p == C1_DZW_HZ_PELNA);
}

/* Zero crossings in `n` frames of the left channel → the frequency. */
static double czestotliwosc(const int16_t *s, uint32_t n)
{
    uint32_t przejscia = 0;
    for (uint32_t i = 1; i < n; i++)
        przejscia += (s[2 * (i - 1)] < 0) != (s[2 * i] < 0);
    return (double)przejscia / 2.0 * C1_DZW_CZESTOTLIWOSC / n;
}

static void proba(void)
{
    int16_t *s = calloc(C1_DZW_PROBA_RAMKI + 100, 2 * sizeof *s), *t = calloc(500, 2 * sizeof *t);
    int szczyt = 0, rowne = 1;
    EXPECT(c1_dzw_proba(s, 0, C1_DZW_PROBA_RAMKI + 100) == C1_DZW_PROBA_RAMKI); /* it ends */
    EXPECT(c1_dzw_proba(s, C1_DZW_PROBA_RAMKI, 10) == 0);
    for (uint32_t i = 0; i < C1_DZW_PROBA_RAMKI; i++) {
        szczyt = abs(s[2 * i]) > szczyt ? abs(s[2 * i]) : szczyt;
        rowne &= s[2 * i] == s[2 * i + 1];
    }
    EXPECT(rowne && szczyt > C1_DZW_PROBA_SZCZYT * 9 / 10 && szczyt <= C1_DZW_PROBA_SZCZYT);
    EXPECT(s[0] == 0 && abs(s[2 * (C1_DZW_PROBA_RAMKI - 1)]) < 50); /* soft start and end: no click */
    {
        double f1 = czestotliwosc(s + 2 * 1000, 8000), f2 = czestotliwosc(s + 2 * (C1_DZW_PROBA_NUTA + 1000), 8000);
        EXPECT(f1 > 650 && f1 < 670 && f2 > 870 && f2 < 890);
    }
    /* written in pieces it is the same as at once */
    for (uint32_t od = 0; od < C1_DZW_PROBA_RAMKI; od += 500) {
        uint32_t n = c1_dzw_proba(t, od, 500);
        if (memcmp(t, s + 2 * od, (size_t)n * C1_DZW_RAMKA_BAJTY) != 0)
            rowne = 0;
    }
    EXPECT(rowne);
    free(s);
    free(t);
}

/* 0.12.3 step 2: DZWIEK_KOREKTOR (a steering client ↔ dzwiek: the setting and, since 0.13.5, its state); POKAZ_USTAWIENIA, USTAWIENIA_MIEJSCE */
static void korektor_komunikaty(void)
{
    int8_t p[C1_KOR_PASMA_N];
    int32_t f[3];
    c1_kor_gotowe_pasma(C1_KOR_LAPTOP, p);
    c1_kor_do_pol(p, f);
    EXPECT(ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_GLOSNIKI, f[0], f[1], f[2], 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_SLUCHAWKI, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_SLUCHAWKI, f[0], f[1], f[2], 0), C1_KIER_OD_DZWIEKU));
    /* 0.13.5 step 1: one type both ways of the client's channel (the state is the setting), no other channel */
    EXPECT(!ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_GLOSNIKI, f[0], f[1], f[2], 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_GLOSNIKI, f[0], f[1], f[2], 0), C1_KIER_OD_NADZORCY));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_BRAK, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU)); /* which output? */
    EXPECT(!ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_MAKS + 1, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_GLOSNIKI, 25, 0, 0, 0), C1_KIER_DO_DZWIEKU)); /* +12.5 dB */
    EXPECT(!ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_GLOSNIKI, 0, (int32_t)0x80000000u, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_GLOSNIKI, 0, 0, 0x10000, 0), C1_KIER_DO_DZWIEKU)); /* band 10 */
    EXPECT(!ok(K(C1_KOM_DZWIEK_KOREKTOR, C1_DZW_WYJSCIE_GLOSNIKI, 0, 0, 0, 1), C1_KIER_DO_DZWIEKU));
    EXPECT(!c1_komunikat_z_deskryptorem(C1_KOM_DZWIEK_KOREKTOR, C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_POKAZ_USTAWIENIA, C1_UST_MIEJSCE_KOREKTOR, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(!ok(K(C1_KOM_POKAZ_USTAWIENIA, 0, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(!ok(K(C1_KOM_POKAZ_USTAWIENIA, C1_UST_MIEJSCA_MAKS + 1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(!ok(K(C1_KOM_POKAZ_USTAWIENIA, C1_UST_MIEJSCE_KOREKTOR, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(!ok(K(C1_KOM_POKAZ_USTAWIENIA, C1_UST_MIEJSCE_KOREKTOR, 1, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_USTAWIENIA_MIEJSCE, C1_UST_MIEJSCE_KOREKTOR, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(!ok(K(C1_KOM_USTAWIENIA_MIEJSCE, C1_UST_MIEJSCE_KOREKTOR, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(!ok(K(C1_KOM_USTAWIENIA_MIEJSCE, C1_UST_MIEJSCA_MAKS + 1, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
}

/* 0.12.3 step 3: DZWIEK_SCENA (a steering client ↔ dzwiek: the setting and, since 0.13.5, its state) */
static void scena_komunikaty(void)
{
    struct c1_prz_scena sc;
    int32_t f[4];
    c1_prz_scena_gotowa(C1_PRZ_KONCERT, &sc);
    c1_prz_do_pol(&sc, f);
    EXPECT(ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_SLUCHAWKI, f[0], f[1], f[2], f[3]), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU)); /* off, all in front */
    EXPECT(ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, f[0], f[1], f[2], f[3]), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, f[0], f[1], f[2], f[3]), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, f[0], f[1], f[2], f[3]), C1_KIER_DO_EKRANU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_BRAK, f[0], f[1], f[2], f[3]), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_MAKS + 1, f[0], f[1], f[2], f[3]), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, 2, f[1], f[2], f[3]), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, 1, 91, f[2], f[3]), C1_KIER_DO_DZWIEKU));   /* 182° */
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, 1, 0, 91 << 8, f[3]), C1_KIER_DO_DZWIEKU)); /* 182° wide */
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, 1, 0, 0, 101 << 24), C1_KIER_DO_DZWIEKU)); /* 101 % */
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, 1, 0, 0, -1), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_GLOSNIKI, 1, (int32_t)0xa6a65a5au, 0, 0x64646464),
              C1_KIER_DO_DZWIEKU)); /* −180°, 180°, 100 %: the ends */
    EXPECT(!c1_komunikat_z_deskryptorem(C1_KOM_DZWIEK_SCENA, C1_KIER_DO_DZWIEKU));
    /* step 4: an output's "Własna" — a = the output + C1_DZW_SCENA_WLASNA, nothing else */
    EXPECT(ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_SCENA_WLASNA + C1_DZW_WYJSCIE_SLUCHAWKI, f[0], f[1], f[2], f[3]),
              C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_SCENA_WLASNA + C1_DZW_WYJSCIE_GLOSNIKI, 0, 0, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_SCENA_WLASNA, f[0], f[1], f[2], f[3]), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_SCENA_WLASNA + C1_DZW_WYJSCIE_MAKS + 1, f[0], f[1], f[2], f[3]),
               C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_WYJSCIE_MAKS + 1 + C1_DZW_WYJSCIE_GLOSNIKI, f[0], f[1], f[2], f[3]),
               C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SCENA, C1_DZW_SCENA_WLASNA + C1_DZW_WYJSCIE_GLOSNIKI, 1, 91, f[2], f[3]),
               C1_KIER_DO_DZWIEKU)); /* 182° */
}

static void komunikaty(void)
{
    EXPECT(ok(K(C1_KOM_DZWIEK_KARTA, C1_DZW_WEZEL_ODTWARZANIE, 0, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(ok(K(C1_KOM_DZWIEK_KARTA, C1_DZW_WEZEL_KONTROLKI, 31, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KARTA, C1_DZW_WEZEL_KONTROLKI, 0, 1, 0, 0), C1_KIER_STEROWANIE)); /* controls: no device */
    EXPECT(!ok(K(C1_KOM_DZWIEK_KARTA, C1_DZW_WEZEL_MAKS + 1, 0, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KARTA, C1_DZW_WEZEL_ODTWARZANIE, 32, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KARTA, C1_DZW_WEZEL_ODTWARZANIE, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU)); /* not from a client */
    EXPECT(ok(K(C1_KOM_DZWIEK_KLIENT, C1_DZW_KLIENT_GUI, 102, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KLIENT, C1_DZW_KLIENCI_MAKS + 1, 102, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KLIENT, C1_DZW_KLIENT_GUI, -1, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(ok(K(C1_KOM_DZWIEK_BEZ_KARTY, 0, 0, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_BEZ_KARTY, 1, 0, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(ok(K(C1_KOM_DZWIEK_OBUDZ, 0, 0, 0, 0, 0), C1_KIER_DO_NADZORCY)); /* 0.18.1: the PCM nodes again */
    EXPECT(!ok(K(C1_KOM_DZWIEK_OBUDZ, 0, 0, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_OBUDZ, 0, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_OBUDZ, 1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY)); /* …once the codec slept */
    EXPECT(!ok(K(C1_KOM_DZWIEK_OBUDZ, 2, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(!ok(K(C1_KOM_DZWIEK_OBUDZ, -1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(!ok(K(C1_KOM_DZWIEK_OBUDZ, 1, 1, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(!ok(K(C1_KOM_DZWIEK_OBUDZ, 0, 0, 0, 0, 1), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_DZWIEK_OTWORZ, 0, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_OTWORZ, C1_DZW_FORMAT_F32, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU)); /* 0.12.3: the ring's format */
    EXPECT(!ok(K(C1_KOM_DZWIEK_OTWORZ, C1_DZW_FORMAT_MAKS + 1, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_OTWORZ, -1, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_OTWORZ, 0, 0, 1, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_OTWORZ, C1_DZW_FORMAT_F32, 0, 192000, 0, 0), C1_KIER_DO_DZWIEKU)); /* 0.30.0: its rate */
    EXPECT(!ok(K(C1_KOM_DZWIEK_OTWORZ, C1_DZW_FORMAT_F32, 0, 44100, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_OTWORZ, C1_DZW_FORMAT_F32, 0, 96000, 1, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_OTWORZ, C1_DZW_FORMAT_F32, C1_DZW_KIER_SLUCHA, 96000, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_TEST, 1, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_TEST, 2, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_TEST, 1, 1, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_TEST, 1, 0, 0, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_ZAPISANO, (int32_t)C1_DZW_PIERSCIEN_MAKS, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_ZAPISANO, 0, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_ZAPISANO, (int32_t)C1_DZW_PIERSCIEN_MAKS + 1, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_ZAPISANO, -1, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_ZAMKNIJ, C1_DZW_OD_RAZU, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_ZAMKNIJ, 2, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_GLOSNOSC, 100, 1, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_GLOSNOSC, 101, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_GLOSNOSC, 50, 2, 0, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_GLOSNOSC, 50, 0, 0, 0, 1), C1_KIER_DO_DZWIEKU)); /* reserved: 0 */
    EXPECT(ok(K(C1_KOM_DZWIEK_STAN, C1_DZW_KARTA_JEST, 50, 0, C1_DZW_WYJSCIE_GLOSNIKI, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_STAN, C1_DZW_KARTA_BRAK, 50, 1, C1_DZW_WYJSCIE_BRAK, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_STAN, C1_DZW_KARTA_BRAK, 50, 0, C1_DZW_WYJSCIE_GLOSNIKI, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_STAN, C1_DZW_KARTA_JEST, 50, 0, C1_DZW_WYJSCIE_BRAK, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_STAN, C1_DZW_KARTA_MAKS + 1, 50, 0, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_STAN, C1_DZW_KARTA_JEST, 50, 0, C1_DZW_WYJSCIE_GLOSNIKI, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_ODTWORZONO, 0, 1, 0, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_ODTWORZONO, 4096, 0, 0, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_ODTWORZONO, 0, 0, 0, 0, 0), C1_KIER_OD_DZWIEKU)); /* nothing taken, not ended */
    EXPECT(!ok(K(C1_KOM_DZWIEK_ODTWORZONO, (int32_t)C1_DZW_PIERSCIEN_MAKS + 1, 0, 0, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_ODTWORZONO, 4096, 0, 96000, 0, 0), C1_KIER_OD_DZWIEKU)); /* 0.30.0: the card's rate, why */
    EXPECT(ok(K(C1_KOM_DZWIEK_ODTWORZONO, 4096, 0, 48000, C1_DZW_HZ_POWOD_MAKS, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_ODTWORZONO, 4096, 0, 48000, C1_DZW_HZ_POWOD_MAKS + 1, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_ODTWORZONO, 4096, 0, 0, 1, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_ODTWORZONO, 4096, 0, 44100, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_KANAL, 0, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KANAL, 0, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_TEST_DZWIEK, 0, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    korektor_komunikaty();
    scena_komunikaty();
    EXPECT(!ok(c1_komunikat_nowy(C1_KOM_DZWIEK_OTWORZ, 1, 0, 0, 0, 0, 0), C1_KIER_DO_DZWIEKU)); /* obiekt: 0 */
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_DZWIEK_OTWORZ, C1_KIER_DO_DZWIEKU) &&
           c1_komunikat_z_deskryptorem(C1_KOM_DZWIEK_KARTA, C1_KIER_STEROWANIE) &&
           c1_komunikat_z_deskryptorem(C1_KOM_DZWIEK_KLIENT, C1_KIER_STEROWANIE) &&
           c1_komunikat_z_deskryptorem(C1_KOM_DZWIEK_KANAL, C1_KIER_OD_NADZORCY) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_DZWIEK_ZAPISANO, C1_KIER_DO_DZWIEKU) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_DZWIEK_STAN, C1_KIER_OD_DZWIEKU));
    EXPECT(c1_dzw_klient_steruje(C1_DZW_KLIENT_GUI) && !c1_dzw_klient_steruje(0) &&
           !c1_dzw_klient_steruje(C1_DZW_KLIENCI_MAKS + 1) && c1_dzw_klient_nazwa(C1_DZW_KLIENCI_MAKS + 1) == NULL);
}

static void klawisze(void)
{
    int g = 50, w = 0;
    EXPECT(c1_dzw_klawisz(KEY_VOLUMEUP, 1, &g, &w) && g == 55 && w == 0);
    EXPECT(c1_dzw_klawisz(KEY_VOLUMEDOWN, 2, &g, &w) && g == 50); /* held: repeats */
    EXPECT(c1_dzw_klawisz(KEY_VOLUMEUP, 0, &g, &w) && g == 50);   /* a release: nothing */
    EXPECT(c1_dzw_klawisz(KEY_MUTE, 1, &g, &w) && w == 1 && g == 50);
    EXPECT(c1_dzw_klawisz(KEY_MUTE, 2, &g, &w) && w == 1); /* the mute key held: once */
    EXPECT(c1_dzw_klawisz(KEY_VOLUMEDOWN, 1, &g, &w) && g == 45 && w == 1); /* quieter: still muted */
    EXPECT(c1_dzw_klawisz(KEY_VOLUMEUP, 1, &g, &w) && g == 50 && w == 0);   /* louder: unmuted */
    g = 98;
    EXPECT(c1_dzw_klawisz(KEY_VOLUMEUP, 1, &g, &w) && g == 100);
    EXPECT(c1_dzw_klawisz(KEY_VOLUMEUP, 1, &g, &w) && g == 100); /* the end of the scale */
    g = 3;
    EXPECT(c1_dzw_klawisz(KEY_VOLUMEDOWN, 1, &g, &w) && g == 0);
    EXPECT(!c1_dzw_klawisz(KEY_A, 1, &g, &w) && !c1_dzw_klawisz(KEY_MICMUTE, 1, &g, &w) && g == 0);
    EXPECT(c1_dzw_gniazdo_sluchawek("Headphone Jack") && c1_dzw_gniazdo_sluchawek("Front Headphone Jack") &&
           c1_dzw_gniazdo_sluchawek("Headphone Jack Phantom"));
    EXPECT(!c1_dzw_gniazdo_sluchawek("Headset Mic Jack") && !c1_dzw_gniazdo_sluchawek("Headphone Mic Jack") &&
           !c1_dzw_gniazdo_sluchawek("Speaker Phantom Jack") && !c1_dzw_gniazdo_sluchawek("Headphone Playback Switch") &&
           !c1_dzw_gniazdo_sluchawek("Line Out Jack") && !c1_dzw_gniazdo_sluchawek(" Jack") && !c1_dzw_gniazdo_sluchawek(""));
    EXPECT(strcmp(c1_dzw_wyjscie_nazwa(C1_DZW_WYJSCIE_SLUCHAWKI), "Słuchawki") == 0 &&
           strcmp(c1_dzw_wyjscie_nazwa(C1_DZW_WYJSCIE_BRAK), "") == 0 && strcmp(c1_dzw_wyjscie_nazwa(7), "") == 0);
}

static void zapamietane(void)
{
    struct c1_dzw_zapamietane z, c;
    uint8_t b[C1_DZW_ZAPIS_BAJTY];
    c1_dzw_zapamietane_domyslne(&z);
    EXPECT(z.glosnosc[C1_DZW_WYJSCIE_GLOSNIKI] == C1_DZW_GLOSNOSC_START && z.wyciszone[C1_DZW_WYJSCIE_SLUCHAWKI] == 0);
    z.glosnosc[C1_DZW_WYJSCIE_GLOSNIKI] = 35;
    z.glosnosc[C1_DZW_WYJSCIE_SLUCHAWKI] = 100;
    z.wyciszone[C1_DZW_WYJSCIE_SLUCHAWKI] = 1;
    EXPECT(c1_dzw_zapamietane_zapisz(&z, b) == sizeof b);
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) == 0 && c.glosnosc[1] == 35 && c.wyciszone[1] == 0 &&
           c.glosnosc[2] == 100 && c.wyciszone[2] == 1);
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b - 1, &c) != 0); /* a wrong length */
    b[4] = 101;                                                    /* the speakers over 100 % */
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0 && c.glosnosc[1] == 35); /* refused: unchanged */
    b[4] = 35;
    b[7] = 2; /* the mute neither 0 nor 1 */
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0);
    b[7] = 1;
    b[0] = 'X';
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0);
    /* 0.12.3 step 2: the equalizer; step 3: the scenes; step 4: "Własna"; 0.13.5: C1G5 with the microphone; C1G4 … C1G1
     * still read */
    c1_kor_gotowe_pasma(C1_KOR_WIECEJ_BASU, z.korektor[C1_DZW_WYJSCIE_GLOSNIKI]);
    c1_kor_gotowe_pasma(C1_KOR_LAPTOP, z.korektor[C1_DZW_WYJSCIE_SLUCHAWKI]);
    c1_prz_scena_gotowa(C1_PRZ_KINO, &z.scena[C1_DZW_WYJSCIE_SLUCHAWKI]);
    c1_prz_scena_gotowa(C1_PRZ_GLOS, &z.scena[C1_DZW_WYJSCIE_GLOSNIKI]);
    z.scena[C1_DZW_WYJSCIE_GLOSNIKI].wlaczona = 0; /* off: its places are remembered */
    c1_prz_scena_gotowa(C1_PRZ_POKOJ, &z.wlasna[C1_DZW_WYJSCIE_SLUCHAWKI]); /* step 4: the headphones' "Własna" */
    z.wlasna[C1_DZW_WYJSCIE_SLUCHAWKI].pasma[3].kierunek = -40;
    EXPECT(!z.wlasna[C1_DZW_WYJSCIE_GLOSNIKI].wlaczona); /* none yet */
    z.mik_poziom = 70; /* 0.13.5: C1G5 with the microphone */
    z.mik_wyciszony = 1;
    EXPECT(c1_dzw_zapamietane_zapisz(&z, b) == 82 && sizeof b == 82 && memcmp(b, "K1G5", 4) == 0);
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) == 0 && c.glosnosc[1] == 35 && c.wyciszone[2] == 1 &&
           memcmp(c.korektor, z.korektor, sizeof c.korektor) == 0 &&
           c1_prz_rowne(&c.scena[2], &z.scena[2]) && c1_prz_rozpoznaj(&c.scena[2]) == C1_PRZ_KINO &&
           !c.scena[1].wlaczona && c1_prz_rozpoznaj(&c.scena[1]) == C1_PRZ_GLOS);
    EXPECT(c.wlasna[2].wlaczona && c.wlasna[2].pasma[3].kierunek == -40 && c1_prz_rozpoznaj(&c.wlasna[2]) < 0 &&
           !c.wlasna[1].wlaczona && c.mik_poziom == 70 && c.mik_wyciszony == 1);
    b[80] = 101; /* the microphone over 100 % */
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0);
    b[80] = 70;
    b[81] = 2; /* its mute neither 0 nor 1 */
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0);
    b[81] = 1;
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G4_BAJTY, &c) != 0); /* "K1G5" of 80 bytes */
    b[54 + 13 + 1] = 91; /* the headphones' "Własna": its first band at 182° */
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0);
    b[54 + 13 + 1] = 0;
    b[54] = 2; /* the speakers' "Własna" neither there nor not */
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0);
    b[54] = 0;
    memcpy(b, "K1G3", 4); /* step 3's record: 54 bytes, no "Własna" */
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0);
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G3_BAJTY, &c) == 0 && c1_prz_rozpoznaj(&c.scena[2]) == C1_PRZ_KINO &&
           !c.wlasna[2].wlaczona && !c.wlasna[1].wlaczona);
    memcpy(b, "K1G4", 4);
    b[28] = 2; /* the speakers' scene neither on nor off */
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G4_BAJTY, &c) != 0);
    b[28] = 0;
    b[28 + 1] = 91; /* the speakers' first band at 182° */
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G4_BAJTY, &c) != 0);
    b[28 + 1] = 0;
    b[28 + 13 + 9] = 101; /* the headphones' first band 101 % away */
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G4_BAJTY, &c) != 0);
    b[28 + 13 + 9] = 20;
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G4_BAJTY, &c) == 0 && c.mik_poziom == C1_DZW_MIK_START &&
           !c.mik_wyciszony); /* step 4's record: the microphone as at the start */
    memcpy(b, "K1G2", 4); /* step 2's record: 28 bytes, the scenes as at the start (0.13.0: Koncert, switched on) */
    EXPECT(c1_dzw_zapamietane_czytaj(b, sizeof b, &c) != 0);
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G2_BAJTY, &c) == 0 && c.glosnosc[1] == 35 &&
           memcmp(c.korektor, z.korektor, sizeof c.korektor) == 0 && c.scena[2].wlaczona &&
           c1_prz_rozpoznaj(&c.scena[2]) == C1_PRZ_KONCERT && !c.wlasna[2].wlaczona);
    b[8 + 3] = 25; /* the speakers' band 3 at +12.5 dB */
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G2_BAJTY, &c) != 0);
    b[8 + 3] = (uint8_t)-25;
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G2_BAJTY, &c) != 0);
    b[8 + 3] = 4;
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G2_BAJTY - 1, &c) != 0);
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G1_BAJTY, &c) != 0); /* "K1G2" of 8 bytes */
    memcpy(b, "K1G1", 4);
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G2_BAJTY, &c) != 0); /* "K1G1" of 28 bytes */
    EXPECT(c1_dzw_zapamietane_czytaj(b, C1_DZW_ZAPIS_G1_BAJTY, &c) == 0 && c.glosnosc[1] == 35 &&
           c1_kor_plaski(c.korektor[1]) && c1_kor_plaski(c.korektor[2]) && c.scena[1].wlaczona &&
           c1_prz_rozpoznaj(&c.scena[1]) == C1_PRZ_KONCERT);
}

/* Step 2: the volume of an output, the output in the state, the pill (the shell → ekran). */
static void komunikaty_kroku2(void)
{
    EXPECT(ok(K(C1_KOM_DZWIEK_GLOSNOSC, 40, 0, C1_DZW_WYJSCIE_SLUCHAWKI, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_GLOSNOSC, 40, 0, C1_DZW_WYJSCIE_BLUETOOTH, 0, 0), C1_KIER_DO_DZWIEKU)); /* 0.31.5 */
    EXPECT(!ok(K(C1_KOM_DZWIEK_GLOSNOSC, 40, 0, C1_DZW_WYJSCIE_GRA_MAKS + 1, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_GLOSNOSC, 40, 0, -1, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_GLOSNOSC, 40, 0, 0, 0, 1), C1_KIER_DO_DZWIEKU)); /* e: 0 */
    EXPECT(ok(K(C1_KOM_DZWIEK_STAN, C1_DZW_KARTA_JEST, 50, 0, C1_DZW_WYJSCIE_SLUCHAWKI, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_STAN, C1_DZW_KARTA_JEST, 50, 0, C1_DZW_WYJSCIE_GRA_MAKS + 1, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(ok(K(C1_KOM_GLOSNOSC_POKAZ, 45, 1, C1_DZW_WYJSCIE_GLOSNIKI, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(ok(K(C1_KOM_GLOSNOSC_POKAZ, 0, 0, C1_DZW_WYJSCIE_BRAK, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(!ok(K(C1_KOM_GLOSNOSC_POKAZ, 45, 0, C1_DZW_WYJSCIE_BRAK, 0, 0), C1_KIER_DO_EKRANU)); /* no card: a = 0 */
    EXPECT(!ok(K(C1_KOM_GLOSNOSC_POKAZ, 101, 0, C1_DZW_WYJSCIE_GLOSNIKI, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(!ok(K(C1_KOM_GLOSNOSC_POKAZ, 45, 2, C1_DZW_WYJSCIE_GLOSNIKI, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(!ok(K(C1_KOM_GLOSNOSC_POKAZ, 45, 0, C1_DZW_WYJSCIE_GLOSNIKI, 0, 1), C1_KIER_DO_EKRANU));
    EXPECT(!ok(K(C1_KOM_GLOSNOSC_POKAZ, 45, 0, C1_DZW_WYJSCIE_GLOSNIKI, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(!ok(c1_komunikat_nowy(C1_KOM_GLOSNOSC_POKAZ, 1, 45, 0, 1, 0, 0), C1_KIER_DO_EKRANU)); /* obiekt: 0 */
    EXPECT(c1_dzw_klient_steruje(C1_DZW_KLIENT_USTAWIENIA) &&
           strcmp(c1_dzw_klient_nazwa(C1_DZW_KLIENT_USTAWIENIA), "Ustawienia") == 0);
}

/* Step 3: the zones' channels, a session's volume and state, the speaker on its bar; a session's gain on its samples. */
static void krok3(void)
{
    float suma[4] = { 0, 0, 0, 0 };
    const int16_t pr[4] = { 32767, -32768, 1000, -3 };
    const uint8_t *b = (const uint8_t *)pr;
    EXPECT(ok(K(C1_KOM_DZWIEK_KLIENT, C1_DZW_KLIENT_STREFA, 300, 2, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KLIENT, C1_DZW_KLIENT_STREFA, 300, 0, 0, 0), C1_KIER_STEROWANIE)); /* which zone */
    EXPECT(!ok(K(C1_KOM_DZWIEK_KLIENT, C1_DZW_KLIENT_STREFA, 300, C1_STREFY_MAKS + 1, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(!ok(K(C1_KOM_DZWIEK_KLIENT, C1_DZW_KLIENT_GUI, 102, 2, 0, 0), C1_KIER_STEROWANIE)); /* gui is no zone */
    EXPECT(!c1_dzw_klient_steruje(C1_DZW_KLIENT_STREFA)); /* a zone never sets the volume */
    EXPECT(ok(K(C1_KOM_DZWIEK_GLOSNOSC, 30, 1, 0, 2, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_GLOSNOSC, 30, 1, C1_DZW_WYJSCIE_GLOSNIKI, 2, 0), C1_KIER_DO_DZWIEKU)); /* both */
    EXPECT(!ok(K(C1_KOM_DZWIEK_GLOSNOSC, 30, 1, 0, C1_STREFY_MAKS + 1, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_DZWIEK_SESJA, 2, 1, 100, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SESJA, 0, 1, 100, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SESJA, 2, 2, 100, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SESJA, 2, 1, 101, 0, 0), C1_KIER_OD_DZWIEKU));
    EXPECT(!ok(K(C1_KOM_DZWIEK_SESJA, 2, 1, 100, 0, 0), C1_KIER_DO_DZWIEKU));
    EXPECT(ok(K(C1_KOM_STREFA_DZWIEK, 2, 1, 1, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(!ok(K(C1_KOM_STREFA_DZWIEK, 2, 1, 1, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(!ok(K(C1_KOM_STREFA_DZWIEK, C1_STREFY_MAKS + 1, 1, 0, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(!ok(K(C1_KOM_STREFA_DZWIEK, 2, 1, 2, 0, 0), C1_KIER_DO_EKRANU));
    EXPECT(ok(K(C1_KOM_STREFA_WYCISZ, 2, 0, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(!ok(K(C1_KOM_STREFA_WYCISZ, 2, 0, 0, 0, 0), C1_KIER_DO_EKRANU)); /* only ekran tells the shell */
    EXPECT(!ok(K(C1_KOM_STREFA_WYCISZ, 0, 0, 0, 0, 0), C1_KIER_OD_EKRANU));
    c1_dzw_dodaj(suma, b, C1_DZW_FORMAT_S16, 2, c1_dzw_wzmocnienie(50, 0)); /* a session at 50 %: 1/8 */
    EXPECT(suma[0] * 32768.0f == 32767.0f / 8 && suma[1] * 32768.0f == -4096.0f && suma[3] * 32768.0f == -3.0f / 8);
    c1_dzw_dodaj(suma, b, C1_DZW_FORMAT_S16, 2, 1.0f);
    EXPECT(suma[2] * 32768.0f == 1125.0f);
    memset(suma, 0, sizeof suma);
    c1_dzw_dodaj(suma, b, C1_DZW_FORMAT_S16, 2, c1_dzw_wzmocnienie(80, 1)); /* muted: nothing */
    EXPECT(suma[0] == 0 && suma[1] == 0 && suma[2] == 0);
}

int main(void)
{
    pierscien();
    czestotliwosci();
    karta_hz();
    proba();
    komunikaty();
    klawisze();
    zapamietane();
    komunikaty_kroku2();
    krok3();
    return C1_TEST_KONIEC("test_dzwiek");
}
