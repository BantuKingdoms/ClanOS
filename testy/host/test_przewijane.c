/* Host tests of a part of a window that scrolls (0.26.0, src/przybornik/c1_przewijane.c): the offset within the content —
 * the wheel in parts of a notch, both ends, content that got shorter; where the pointer is in the content; drawing
 * clipped to the part, nothing beside it while everything fits, the fades and the bar when it does not; the elements for
 * the screen's description at their place in the window. ASan/UBSan build. */
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "c1_klient.h"
#include "c1_komunikat.h"
#include "c1_memfd.h"
#include "c1_odbior.h"
#include "c1_opis.h"
#include "c1_opis_klient.h"
#include "c1_przewijane.h"
#include "c1_rysuj.h"
#include "c1_test_host.h"

#define SZER 200
#define WYS 160
#define TLO 0xff102030u
#define ZNAK 0xffffffffu

static uint32_t px[SZER * WYS];

static struct c1_obraz okno(void)
{
    for (size_t i = 0; i < SZER * WYS; i++)
        px[i] = TLO;
    return (struct c1_obraz){ px, SZER, WYS, SZER };
}

static void t_ruch(void)
{
    struct c1_przewijane p = { 0 };
    c1_przewijane_ustaw(&p, 20, 40, 100, 90, 80); /* everything fits: the wheel does nothing */
    EXPECT(c1_przewijane_maks(&p) == 0 && !c1_przewijane_ruch(&p, 5 * C1_PRZEWIN_ZABEK, 66) && p.przes == 0);
    c1_przewijane_ustaw(&p, 20, 40, 100, 90, 250);
    EXPECT(c1_przewijane_maks(&p) == 160);
    EXPECT(c1_przewijane_ruch(&p, C1_PRZEWIN_ZABEK, 66) && p.przes == 66);
    /* a touchpad: a notch in 120 parts moves as far as one notch, no part of a pixel lost */
    for (int i = 0; i < C1_PRZEWIN_ZABEK; i++)
        c1_przewijane_ruch(&p, 1, 66);
    EXPECT(p.przes == 132);
    EXPECT(c1_przewijane_ruch(&p, C1_PRZEWIN_MAKS, 66) && p.przes == 160);
    EXPECT(!c1_przewijane_ruch(&p, C1_PRZEWIN_ZABEK, 66) && p.przes == 160); /* the end: no redraw */
    c1_przewijane_ustaw(&p, 20, 40, 100, 90, 120); /* an application removed: the offset follows */
    EXPECT(p.przes == 30);
    EXPECT(c1_przewijane_ruch(&p, -C1_PRZEWIN_MAKS, 66) && p.przes == 0);
}

static void t_wskaznik(void)
{
    struct c1_przewijane p = { 0 };
    c1_przewijane_ustaw(&p, 20, 40, 100, 90, 250);
    c1_przewijane_ruch(&p, C1_PRZEWIN_ZABEK, 50);
    EXPECT(c1_przewijane_y(&p, 40) == 50 && c1_przewijane_y(&p, 129) == 139);
    EXPECT(c1_przewijane_y(&p, 39) == -1 && c1_przewijane_y(&p, 130) == -1); /* the title above, the line below */
}

/* The content — one white field over all of it and far beyond — drawn; how many pixels changed outside the part. */
static int poza(struct c1_przewijane *p, const struct c1_motyw *m, int *pasek)
{
    struct c1_obraz o = okno(), l = c1_przewijane_poczatek(&o, p);
    int n = 0;
    c1_prostokat(&l, 0, -p->przes - 50, SZER, p->tresc + 100, ZNAK);
    c1_przewijane_koniec(&o, m, p);
    *pasek = 0;
    for (int32_t y = 0; y < WYS; y++)
        for (int32_t x = 0; x < SZER; x++)
            if (y < p->y || y >= p->y + p->wys)
                n += px[y * SZER + x] != TLO;
            else if (x >= p->x + p->w)
                *pasek += px[y * SZER + x] != ZNAK;
    return n;
}

static void t_rysowanie(void)
{
    const struct c1_motyw *m = c1_motyw(0);
    struct c1_przewijane p = { 0 };
    int pasek;
    c1_przewijane_ustaw(&p, 20, 40, 100, 90, 90); /* it fits exactly: the content as drawn, no fade, no bar */
    EXPECT(poza(&p, m, &pasek) == 0 && pasek == 0);
    EXPECT(px[40 * SZER + 60] == ZNAK && px[129 * SZER + 60] == ZNAK && p.tlo == TLO);
    c1_przewijane_ustaw(&p, 20, 40, 100, 90, 250);
    EXPECT(poza(&p, m, &pasek) == 0 && pasek > 0);
    EXPECT(px[40 * SZER + 60] == ZNAK && px[129 * SZER + 60] == TLO); /* more only below: only that edge fades */
    EXPECT(px[129 * SZER + 150] == ZNAK); /* what is beside the part never fades */
    c1_przewijane_ruch(&p, C1_PRZEWIN_MAKS, 66);
    EXPECT(poza(&p, m, &pasek) == 0 && px[40 * SZER + 60] == TLO && px[129 * SZER + 60] == ZNAK);
}

/* The elements ekran gets for a surface whose middle scrolls: at their place in the window, cut to the part, the ones
 * hardly visible left out. */
static void t_opis(void)
{
    struct c1_powierzchnia pow = { .id = 1, .szer = SZER, .wys = WYS, .szer_px = SZER, .wys_px = WYS };
    struct c1_opis_el el[C1_OPIS_MAKS];
    uint8_t buf[sizeof(struct c1_opis_naglowek) + 4 * sizeof(struct c1_opis_el)];
    struct c1_klient k = { 0 };
    struct c1_komunikat m;
    int g[2], fd = -1, jeden = 1;
    EXPECT(socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, g) == 0);
    EXPECT(setsockopt(g[1], SOL_SOCKET, SO_PASSCRED, &jeden, sizeof jeden) == 0);
    k.fd = g[0];
    c1_opis_ustaw(1);
    c1_el_od_nowa(&pow, "Sklep");
    c1_el_widok(40, 90);
    c1_el(C1_EL_PRZYCISK, "Cały", 10, 20, 50, 30, 0);
    c1_el(C1_EL_PRZYCISK, "Pół nad", 10, -10, 50, 30, 0);  /* 20 of its 30 px show */
    c1_el(C1_EL_PRZYCISK, "Prawie nic", 10, 80, 50, 30, 0); /* 10 of 30: a click would miss it */
    c1_el(C1_EL_PRZYCISK, "Pod spodem", 10, 200, 50, 30, 0);
    c1_el_widok(0, 0);
    c1_el(C1_EL_PRZYCISK, "Poza częścią", 10, 135, 50, 20, 0);
    c1_opis_wyslij(&k, &pow);
    EXPECT(c1_odbierz_komunikat(g[1], getuid(), C1_KIER_DO_EKRANU, &m, &fd) == C1_ODB_JEST && m.typ == C1_KOM_OPIS);
    EXPECT(m.a == 4 && c1_memfd_czytaj(fd, buf, sizeof buf) == 0);
    EXPECT(c1_opis_sprawdz(buf, sizeof buf, C1_OPIS_OD_KLIENTA, SZER, WYS, el) == 4);
    EXPECT(strcmp(el[1].nazwa, "Cały") == 0 && el[1].y == 60 && el[1].h == 30);
    EXPECT(strcmp(el[2].nazwa, "Pół nad") == 0 && el[2].y == 40 && el[2].h == 20);
    EXPECT(strcmp(el[3].nazwa, "Poza częścią") == 0 && el[3].y == 135 && el[3].h == 20);
    c1_opis_usun(&pow);
    close(fd), close(g[0]), close(g[1]);
}

int main(void)
{
    t_ruch();
    t_wskaznik();
    t_rysowanie();
    t_opis();
    return C1_TEST_KONIEC("test_przewijane");
}
