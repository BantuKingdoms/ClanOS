/* C1 strefa — a file from Pliki to the zone (0.11.0 step 3, ADR 0052; "Wyślij do…", "Otwórz w…"): nadzorca reads it
 * from skarbiec (after the user's gesture in C1's menu) and gives it in pieces — STREFA_DO_PLIK (the size, a name of C1
 * in a memfd, "otworz"), then STREFA_DO_KAWALEK (1 MiB in a memfd), the next one after our STREFA_DO_ODP DALEJ. Here the
 * agent gets PLIK and BAJTY frames on the files port (c1_pliki_strefy.h), as its credit allows; it answers ODEBRANY
 * (saved in the session's folder "Z C1", or not) — STREFA_DO_ODP GOTOWE to nadzorca. One file at a time; a file waits
 * up to CZEKAJ_S for the agent (a session that just started: its agent connects a few seconds after the machine).
 * 0.11.0 step 4: files dropped on the window — ekran's UPUSC_STREFA becomes the agent's UPUSC frame (how many, where),
 * ahead of their PLIK frames (tryb UPUSC); it waits for the agent as a file does.
 * Under mz.zamek: pliki_do_* are called by pliki.c (the processor threads and the main thread) and okno.c. */
#include <string.h>
#include <unistd.h>

#include "c1_dokument.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_teraz.h"
#include "pliki.h"

#define CZEKAJ_S 120.0

static struct {
    int jest, naglowek;     /* a file being sent; its PLIK frame went into the stream */
    int odp;                /* owed to nadzorca: C1_PLIK_DALEJ or C1_PLIK_GOTOWE (0: nothing) */
    int wynik;              /* GOTOWE: 0 saved in the zone, 1 not */
    uint32_t nr;
    uint64_t rozmiar, wyslane;
    int otworz;
    double od;
    char nazwa[C1_DOK_NAZWA];
} d;
static struct {
    int jest;
    uint32_t x, y, n, oczekuje; /* oczekuje: dropped files covered by the last UPUSC frame sent */
    double od;
} up;                               /* a drop for the agent (0.11.0 step 4) */
static uint8_t kaw[C1_DOK_KAWALEK]; /* the piece from nadzorca, sent from kaw_od on */
static uint32_t kaw_n, kaw_od;
static unsigned long l_wyslane, l_nieudane;

static void zakoncz(int wynik, const char *powod)
{
    if (wynik != 0)
        c1_log(TAG, "pliki: plik %u z C1 — koniec: %s", d.nr, powod);
    d.odp = C1_PLIK_GOTOWE, d.wynik = wynik;
    kaw_n = kaw_od = 0;
    obudz();
}

void pliki_do_plik(const struct c1_komunikat *k, int fd)
{
    struct c1_komunikat o;
    if (d.jest || d.odp || fd < 0 || c1_memfd_czytaj(fd, d.nazwa, (size_t)k->c) != 0 ||
        !c1_dok_nazwa_poprawna(d.nazwa, (size_t)k->c)) {
        o = c1_komunikat_nowy(C1_KOM_STREFA_DO_ODP, k->obiekt, C1_PLIK_GOTOWE, 1, 0, 0, 0);
        if (c1_kanal_wyslij(FD_NADZORCA, &o, sizeof o, -1) != 0) /* nadzorca sends one at a time: this is a bad one */
            mz.nieznane++;
        return;
    }
    d.nazwa[k->c] = '\0';
    d.jest = 1, d.naglowek = 0;
    d.nr = k->obiekt;
    d.rozmiar = c1_kom_u64(k->a, k->b);
    d.wyslane = 0;
    d.otworz = k->d;
    d.od = c1_teraz();
    kaw_n = kaw_od = 0;
    if (d.otworz == C1_PS_TRYB_OKNO)
        okno_plik(); /* the user picked it for a program (pliki_okno.c) */
    c1_log(TAG, "pliki: plik %u z C1 do strefy (%llu B)%s", d.nr, (unsigned long long)d.rozmiar,
           d.otworz == C1_PS_TRYB_OTWORZ ? ", otworzyć" : d.otworz == C1_PS_TRYB_UPUSC ? ", upuszczony na okno" :
           d.otworz == C1_PS_TRYB_OKNO ? ", dla programu" : "");
}

void pliki_do_kawalek(const struct c1_komunikat *k, int fd)
{
    uint64_t zostalo = d.rozmiar - d.wyslane - (kaw_n - kaw_od);
    if (!d.jest || k->obiekt != d.nr || kaw_od < kaw_n || (uint64_t)k->a > zostalo || fd < 0 ||
        c1_memfd_sprawdz(fd, (size_t)k->a) != 0 || pread(fd, kaw, (size_t)k->a, 0) != (ssize_t)k->a) {
        if (d.jest && k->obiekt == d.nr) {
            zakoncz(1, "zły kawałek od nadzorcy");
        }
        return;
    }
    kaw_n = (uint32_t)k->a, kaw_od = 0;
}

void pliki_do_upusc(uint32_t x, uint32_t y, uint32_t n)
{
    if (n == 0)
        return;
    up.jest = 1, up.x = x, up.y = y, up.n = n, up.od = c1_teraz();
    c1_log(TAG, "pliki: upuszczono %u plików na okno", n);
    obudz();
}

void pliki_do_dalej(void)
{
    struct c1_ps_ramka r;
    if (up.jest && c1_teraz() - up.od > CZEKAJ_S)
        up.jest = 0;
    if (!up.jest && !d.jest && up.oczekuje > 0 && c1_teraz() - up.od > CZEKAJ_S)
        up.oczekuje = 0;
    if (up.jest && pliki_polaczony() && !(d.jest && d.naglowek)) { /* never in the middle of a file's frames */
        r = (struct c1_ps_ramka){ .typ = C1_PS_UPUSC, .nr = up.n, .x = up.x, .y = up.y };
        if (pliki_dopisz(&r) == 0)
            up.oczekuje = up.n, up.jest = 0;
    }
    if (!d.jest || !pliki_polaczony())
        return;
    if (!d.naglowek) {
        if (d.otworz == C1_PS_TRYB_UPUSC && (up.jest || up.oczekuje == 0))
            return; /* UPUSC_STREFA from ekran may arrive after STREFA_DO_PLIK from nadzorca: never send PLIK first */
        r = (struct c1_ps_ramka){ .typ = C1_PS_PLIK, .nr = d.nr, .rozmiar = d.rozmiar, .dodatek = (uint32_t)d.otworz,
                                  .nl = (uint8_t)strlen(d.nazwa) };
        memcpy(r.nazwa, d.nazwa, r.nl);
        if (pliki_dopisz(&r) != 0)
            return;
        if (d.otworz == C1_PS_TRYB_UPUSC)
            up.oczekuje--;
        d.naglowek = 1;
        if (d.rozmiar > 0)
            d.odp = C1_PLIK_DALEJ; /* the first piece, please */
        obudz();
    }
    while (kaw_od < kaw_n && pliki_wolne() >= C1_PS_RAMKA_MAKS + 64) { /* room for small frames stays */
        r = (struct c1_ps_ramka){ .typ = C1_PS_BAJTY, .nr = d.nr, .dane = kaw + kaw_od };
        r.dl = kaw_n - kaw_od < C1_PS_DANE_MAKS ? kaw_n - kaw_od : C1_PS_DANE_MAKS;
        if (pliki_dopisz(&r) != 0)
            return;
        kaw_od += r.dl;
        d.wyslane += r.dl;
        if (kaw_od == kaw_n && d.wyslane < d.rozmiar) {
            d.odp = C1_PLIK_DALEJ; /* the piece is in the stream: the next one */
            obudz();
        }
    }
}

void pliki_do_odebrany(uint32_t nr, uint32_t wynik)
{
    if (!d.jest || nr != d.nr || d.wyslane < d.rozmiar || !d.naglowek)
        return; /* not the file being sent, or before all its bytes: the agent's mistake — the time limit ends it */
    d.jest = 0;
    if (wynik == 0)
        l_wyslane++;
    zakoncz((int)wynik, "strefa nie zapisała");
}

void pliki_do_rozlacz(void)
{
    up.oczekuje = 0;
    if (d.jest && d.naglowek) { /* the agent went with the file half sent */
        d.jest = 0;
        zakoncz(1, "agent odszedł");
    }
    /* not started yet (the guest's vsock device resets while the machine starts): it waits for the agent (CZEKAJ_S) */
}

void pliki_do_obsluz(void)
{
    struct c1_komunikat k;
    if (d.jest && c1_teraz() - d.od > CZEKAJ_S + (double)(d.rozmiar >> 20)) { /* no agent, or it never answered */
        d.jest = 0;
        zakoncz(1, "strefa nie odebrała w czasie");
    }
    if (!d.odp)
        return;
    k = c1_komunikat_nowy(C1_KOM_STREFA_DO_ODP, d.nr, d.odp, d.odp == C1_PLIK_GOTOWE ? d.wynik : 0, 0, 0, 0);
    if (d.odp == C1_PLIK_GOTOWE) {
        l_nieudane += d.wynik != 0;
        c1_log(TAG, "pliki: plik %u z C1 — %s", d.nr, d.wynik == 0 ? "w strefie" : "nie odebrany");
    }
    d.odp = 0;
    if (c1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        mz.nieznane++;
}

void pliki_do_podsumowanie(void)
{
    if (l_wyslane || l_nieudane)
        c1_log(TAG, "pliki: z C1 do strefy %lu, nieudane %lu", l_wyslane, l_nieudane);
}
