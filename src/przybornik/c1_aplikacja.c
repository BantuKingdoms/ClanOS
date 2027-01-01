#include "c1_aplikacja.h"
#include "c1_opis_klient.h"

#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>

#include <fcntl.h>

#include <unistd.h>

#include <linux/input-event-codes.h>

#include "c1_jezyk.h"
#include "c1_kanal.h"
#include "c1_klatka.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_schowek.h"
#include "c1_uslugi.h"

#define ODSTEP_OKNA 8 /* a window between the bars: the gap under the top one (ekran: miejsce_okna) */

void c1_apl_odswiez(struct c1_apl *a)
{
    a->okno.brudna = 1;
}

void c1_apl_kopiuj(struct c1_apl *a, const char *t, size_t n)
{
    struct c1_komunikat m = c1_komunikat_nowy(C1_KOM_SCHOWEK_USTAW, a->okno.id, (int32_t)n, 0, 0, 0, 0);
    int fd;
    if (!c1_schowek_dobry((const uint8_t *)t, n) || (fd = c1_memfd_z_danymi("c1-schowek", t, n)) < 0)
        return;
    if (c1_kanal_wyslij(a->k.fd, &m, sizeof m, fd) != 0)
        c1_log(a->tag, "schowek: ekran nie przyjął tekstu");
    close(fd);
}

void c1_apl_wklej(struct c1_apl *a)
{
    c1_wyslij(&a->k, c1_komunikat_nowy(C1_KOM_SCHOWEK_DAJ, a->okno.id, 0, 0, 0, 0, 0));
}

/* SCHOWEK from ekran: the text to the window (checked again: it may have come from a zone). */
static void schowek(struct c1_apl *a, const struct c1_komunikat *m, int fd)
{
    static char t[C1_SCHOWEK_MAKS];
    if (a->wklej != NULL && m->obiekt == a->okno.id && c1_memfd_czytaj(fd, t, (size_t)m->a) == 0 &&
        c1_schowek_dobry((const uint8_t *)t, (size_t)m->a))
        a->wklej(t, (size_t)m->a);
    close(fd);
}

static const struct c1_motyw *c1_apl_motyw(const struct c1_apl *a)
{
    return c1_motyw(a->k.ustawienia[C1_UST_MOTYW]);
}

static void rysuj(struct c1_apl *a)
{
    struct c1_obraz *o = c1_pow_rysuj(&a->okno);
    const struct c1_motyw *m = c1_apl_motyw(a);
    if (o == NULL)
        return;
    c1_el_od_nowa(&a->okno, a->tytul); /* 0.10.2 step 2: the window's elements, drawn below */
    c1_ramka_okna(o, m, c1_t(a->tytul), a->aktywne, a->najechany);
    if (a->rysuj)
        a->rysuj(o, m);
    c1_pow_zatwierdz(&a->k, &a->okno);
}

_Noreturn static void zamknij(struct c1_apl *a, const char *kto)
{
    c1_log(a->tag, "okno zamknięte %s", kto);
    if (a->zamykanie)
        a->zamykanie();
    exit(0);
}

void c1_apl_zamknij(struct c1_apl *a)
{
    zamknij(a, "przyciskiem");
}

static void wskaznik(struct c1_apl *a, const struct c1_komunikat *m)
{
    enum c1_trafienie t = m->c == C1_WSK_WYJSCIE ? C1_TR_BRAK : c1_trafienie_ramki((uint32_t)a->szer, (uint32_t)a->wys, m->a, m->b);
    int najechany = (t == C1_TR_ZAMKNIJ || t == C1_TR_MINIMALIZUJ) ? (int)t : 0;
    if (najechany != a->najechany) {
        a->najechany = najechany;
        c1_apl_odswiez(a);
    }
    if (m->c == C1_WSK_WCISNIECIE && m->d == C1_PRZYCISK_LEWY) {
        a->wcisniety = (int)t;
        if (t == C1_TR_TYTUL && !a->w_powitaniu)
            c1_wyslij(&a->k, c1_komunikat_nowy(C1_KOM_PRZECIAGNIJ, a->okno.id, 0, 0, 0, 0, 0));
    } else if (m->c == C1_WSK_PUSZCZENIE && m->d == C1_PRZYCISK_LEWY) {
        if (t == C1_TR_ZAMKNIJ && a->wcisniety == C1_TR_ZAMKNIJ)
            zamknij(a, "przez użytkownika");
        if (t == C1_TR_MINIMALIZUJ && a->wcisniety == C1_TR_MINIMALIZUJ)
            c1_wyslij(&a->k, c1_komunikat_nowy(C1_KOM_MINIMALIZUJ, a->okno.id, 0, 0, 0, 0, 0));
        a->wcisniety = 0;
    }
    a->mody = (unsigned)m->e;
    if (a->wskaznik && (t == C1_TR_TRESC || m->c == C1_WSK_PUSZCZENIE || m->c == C1_WSK_WYJSCIE))
        a->wskaznik(m->c, m->a, m->b, m->d);
}

/* One message of ekran for the window (no descriptor). */
static void komunikat(struct c1_apl *a, const struct c1_komunikat *m0)
{
    const struct c1_komunikat m = *m0;
    switch (m.typ) {
    case C1_KOM_WSKAZNIK:
        if (m.obiekt == a->okno.id)
            wskaznik(a, &m);
        break;
    case C1_KOM_PRZEWIN:
        if (m.obiekt == a->okno.id && a->przewin &&
            c1_trafienie_ramki((uint32_t)a->szer, (uint32_t)a->wys, m.a, m.b) == C1_TR_TRESC) {
            a->zrodlo_przewijania = m.e;
            a->przewin(m.a, m.b, m.c, m.d);
        }
        break;
    case C1_KOM_SZCZYPANIE: /* 0.30.0; its end also when the pointer left the content meanwhile */
        if (m.obiekt == a->okno.id && a->szczypanie &&
            (m.c != C1_SZCZYP_START || c1_trafienie_ramki((uint32_t)a->szer, (uint32_t)a->wys, m.a, m.b) == C1_TR_TRESC))
            a->szczypanie(m.c, m.a, m.b, m.d);
        break;
    case C1_KOM_KLAWISZ:
        if (a->wklej != NULL && m.a == KEY_V && m.b == 1 && (m.c & C1_MOD_CTRL) && !(m.c & C1_MOD_ALT))
            c1_apl_wklej(a); /* 0.11.0 step 5: Ctrl+V — the text comes as SCHOWEK */
        else if (a->klawisz)
            a->klawisz((unsigned)m.a, m.b, (unsigned)m.c);
        break;
    case C1_KOM_ZAMKNIJ:
        if (m.obiekt == a->okno.id)
            zamknij(a, "z dolnego paska");
        break;
    case C1_KOM_FOKUS:
        a->aktywne = m.a;
        c1_apl_odswiez(a);
        break;
    case C1_KOM_USTAWIENIE:
    case C1_KOM_WITAJ:
    case C1_KOM_TRYB:
    case C1_KOM_ODSWIEZANIE:
        c1_apl_odswiez(a);
        break;
    default:
        if (a->inne != NULL && m.obiekt == a->okno.id)
            a->inne(&m);
        break;
    }
}

/* 0.30.2: the window on this screen, in interface px: never wider than it, never taller than ekran takes a window (under
 * the top bar); one whose content follows its size stands whole between the bars. */
static void rozmiar(struct c1_apl *a)
{
    int32_t pod = a->k.wys_ekranu - C1_PASEK_GORNY, miejsce = pod - C1_PASEK_DOLNY - ODSTEP_OKNA;
    while (pod > 0 && c1_na_ekran(pod) > a->k.wys_px - c1_na_ekran(C1_PASEK_GORNY)) /* interface px round up */
        pod--;
    a->szer = a->chce_szer < a->k.szer_ekranu ? a->chce_szer : a->k.szer_ekranu;
    a->wys = a->chce_wys < pod ? a->chce_wys : pod;
    if (a->elastyczne && a->wys > miejsce)
        a->wys = miejsce;
}

void c1_apl_uruchom(struct c1_apl *a)
{
    struct c1_powierzchnia *pow[1] = { &a->okno };
    int i;
#define X_TYTUL(n, apl, profil, uid, program, tag, tytul, ...) [apl] = tytul,
    static const char *const tytuly[C1_APL_MAKS + 1] = { C1_APLIKACJE(X_TYTUL) };
    a->tytul = a->numer >= 1 && a->numer <= C1_APL_MAKS ? tytuly[a->numer] : "?";
    c1_klatka_w_usludze(a->tag);
    for (i = 0; i < C1_APL_KANALY; i++)
        if (a->kanaly[i].dane == NULL || fcntl(a->kanaly[i].fd, F_SETFL, O_NONBLOCK) != 0)
            a->kanaly[i].fd = -1;
    c1_klient_start(&a->k, a->tag);
    if (a->w_powitaniu)
        c1_ramka_przyciski(C1_RAMKA_ZAMKNIJ);
    a->chce_szer = a->szer, a->chce_wys = a->wys;
    rozmiar(a);
    c1_pow_utworz(&a->k, &a->okno, 1, a->szer, a->wys, C1_POW_OKNO, a->w_powitaniu ? C1_POW_SRODEK : 0, 0);
    rysuj(a);
    c1_log(a->tag, "okno gotowe (%dx%d, skala %d %%)", (int)a->szer, (int)a->wys, c1_skala());
    for (;;) {
        struct pollfd p[1 + C1_APL_KANALY];
        struct c1_komunikat m;
        int czas = a->zegar ? a->zegar() : -1, fd;
        if (a->okno.brudna)
            rysuj(a);
        p[0].fd = a->k.fd;
        p[0].events = POLLIN;
        for (i = 0; i < C1_APL_KANALY; i++) {
            p[1 + i].fd = a->kanaly[i].fd; /* -1: poll skips it */
            p[1 + i].events = POLLIN;
        }
        if (poll(p, 1 + C1_APL_KANALY, czas) < 0 && errno != EINTR)
            c1_koniec(a->tag, "poll: %s", strerror(errno));
        for (i = 0; i < C1_APL_KANALY; i++) {
            if (a->kanaly[i].fd < 0)
                continue;
            if (p[1 + i].revents & POLLNVAL) /* the application closed it */
                a->kanaly[i].fd = -1;
            else if (p[1 + i].revents & (POLLIN | POLLHUP | POLLERR))
                a->kanaly[i].dane();
        }
        while (c1_odbierz_fd(&a->k, pow, 1, &m, &fd)) {
            if (fd >= 0) { /* only SCHOWEK carries one */
                schowek(a, &m, fd);
                continue;
            }
            komunikat(a, &m);
        }
        if (a->k.nowa_skala) { /* 0.21.0 step 3 (ADR 0089): the window again, in its size at the new scale */
            a->k.nowa_skala = 0;
            rozmiar(a);
            c1_pow_zamien(&a->k, &a->okno, a->szer, a->wys);
            c1_log(a->tag, "okno w skali %d %% (%dx%d px)", c1_skala(), (int)a->okno.szer_px, (int)a->okno.wys_px);
        }
        if (a->okno.brudna)
            rysuj(a);
    }
}
