/* C1 dzwiek — the clients (split from main.c before the microphone, 0.13.5 step 1): their channels and messages, each
 * one's stream (strumien.c: its ring, its rate), the volume and mute of C1's outputs and of each
 * zone's session (step 3 of 0.12.0), what the steering clients hear (DZWIEK_STAN, DZWIEK_SESJA, the equalizer's and the
 * scene's state) and the mixing of every stream's period into the sum. Trust boundary: the clients are hostile — every
 * message is checked field by field (c1_odbierz_komunikat with the client's UID), the ring copied before use; a client
 * that breaks the rules or sends ODRZUCONE_MAKS bad messages loses its channel. See main.c and docs/komponenty/dzwiek.md. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#include "dzwiek.h"
#include "c1_dzw_tor.h"
#include "c1_kanal.h"
#include "c1_komunikat.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "c1_teraz.h"

#define ODRZUCONE_MAKS 16   /* a client that sends this many bad messages loses its channel */
#define ZGLOS_CO C1_DZW_OKRES /* DZWIEK_ODTWORZONO after each period taken (or at the end): a zone gives its guest
                               * back each transfer when it was played (step 3) */

struct klient {
    int fd, rodzaj, strefa;   /* strefa: the zone of a client STREFA (1..C1_STREFY_MAKS), else 0 */
    int mik_wolno;            /* 0.13.5: it may hear the microphone — its row says so (a zone: nadzorca, DZWIEK_KLIENT d) */
    uid_t uid;
    struct strumien s;        /* what it plays (s.pierscien NULL: nothing) */
    int zerwany;              /* step 3: the card failed while it played — ZAPISANO already on its way is no broken rule */
    uint32_t niezgloszone;    /* taken since the last ODTWORZONO */
    unsigned odrzucone;
};

static struct klient klienci[KLIENCI_MAKS];
static int glosnosc[C1_DZW_WYJSCIE_GRA_MAKS + 1] = { 0, C1_DZW_GLOSNOSC_START, C1_DZW_GLOSNOSC_START, -1 }; /* -1: not yet */
static int wyciszone[C1_DZW_WYJSCIE_GRA_MAKS + 1];
double cisza_od;          /* CLOCK_MONOTONIC when the last stream ended */
static struct sesja {
    int glosnosc, wyciszona; /* the session's own, on top of C1's (step 3) */
    int gra, zgloszona;      /* it plays now; what the steering clients were told (-1: nothing yet) */
    double gral;             /* when frames of it were last taken */
} sesje[C1_STREFY_MAKS + 1];

static void wyslij(struct klient *k, struct c1_komunikat m)
{
    if (c1_kanal_wyslij(k->fd, &m, sizeof m, -1) != 0 && errno != EAGAIN)
        c1_log(TAG, "klient %s: wysłanie nieudane: %s", c1_dzw_klient_nazwa(k->rodzaj), strerror(errno));
}

/* e: the microphone (0.13.5) — to a steering client only */
static struct c1_komunikat stan(const struct klient *k)
{
    int karta = bezprz_gra() ? C1_DZW_KARTA_JEST : stan_karty, jest = karta == C1_DZW_KARTA_JEST, w = wyjscie_teraz();
    return c1_komunikat_nowy(C1_KOM_DZWIEK_STAN, 0, karta, glosnosc[w], wyciszone[w], jest ? w : C1_DZW_WYJSCIE_BRAK,
                             c1_dzw_klient_steruje(k->rodzaj) ? mikrofon_pole() : 0);
}

/* To the client in slot i (mikrofon.c). */
void klient_wyslij(int i, struct c1_komunikat m)
{
    if (i >= 0 && i < KLIENCI_MAKS && klienci[i].fd >= 0)
        wyslij(&klienci[i], m);
}

void klienci_stan_wszystkim(void)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        if (klienci[i].fd >= 0)
            wyslij(&klienci[i], stan(&klienci[i]));
}

/* 0.12.3 steps 2–3: what an output plays (its equalizer: korektor_stan, its scene: przestrzen_stan) of `wyjscie` to every
 * steering client (BRAK: of both outputs to `jeden` only, a new one). */
static void wyjscie_zglos(struct klient *jeden, int wyjscie, struct c1_komunikat (*stan_wyjscia)(int))
{
    for (int i = 0; i < KLIENCI_MAKS; i++) {
        struct klient *k = &klienci[i];
        if (k->fd < 0 || !c1_dzw_klient_steruje(k->rodzaj) || (jeden != NULL && k != jeden))
            continue;
        for (int w = C1_DZW_WYJSCIE_GLOSNIKI; w <= C1_DZW_WYJSCIE_MAKS; w++)
            if (wyjscie == C1_DZW_WYJSCIE_BRAK || w == wyjscie)
                wyslij(k, stan_wyjscia(w));
    }
}

static struct c1_komunikat sesja(int nr)
{
    const struct sesja *z = &sesje[nr];
    return c1_komunikat_nowy(C1_KOM_DZWIEK_SESJA, 0, nr, z->gra, z->glosnosc, z->wyciszona, mikrofon_sesja(nr));
}

/* Which session plays (C1_DZW_GRA_S after its last frames), its volume, its mute — to the steering clients when it
 * changed; to one new steering client `nowy`: every session that is not as at the start. */
static void sesje_zglos(struct klient *nowy)
{
    double t = c1_teraz();
    for (int nr = 1; nr <= C1_STREFY_MAKS; nr++) {
        struct sesja *z = &sesje[nr];
        int stan;
        z->gra = z->gral > 0 && t - z->gral < C1_DZW_GRA_S;
        stan = z->gra | z->wyciszona << 1 | z->glosnosc << 2 | mikrofon_sesja(nr) << 10; /* 0.13.5 step 2: its microphone */
        if (nowy != NULL) {
            if (stan != (C1_DZW_SESJA_START << 2))
                wyslij(nowy, sesja(nr));
            continue;
        }
        if (stan == z->zgloszona)
            continue;
        z->zgloszona = stan;
        for (int i = 0; i < KLIENCI_MAKS; i++)
            if (klienci[i].fd >= 0 && c1_dzw_klient_steruje(klienci[i].rodzaj))
                wyslij(&klienci[i], sesja(nr));
    }
}

static void zamknij_strumien(struct klient *k, int zglos)
{
    strumien_zamknij(&k->s);
    if (zglos && k->fd >= 0)
        wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_ODTWORZONO, 0, (int32_t)k->niezgloszone, 1, 0, 0, 0));
    k->niezgloszone = 0;
    cisza_od = c1_teraz();
}

static void usun_klienta(struct klient *k, const char *powod)
{
    c1_log(TAG, "klient %s: koniec (%s)", c1_dzw_klient_nazwa(k->rodzaj), powod);
    zamknij_strumien(k, 0);
    mikrofon_zamknij((int)(k - klienci), 0);
    bezprz_zamknij((int)(k - klienci));
    close(k->fd);
    k->fd = -1;
}

static void otworz(struct klient *k, int fd, int format, int hz)
{
    if (fd < 0 || strumien_otworz(&k->s, fd, format, hz) != 0) {
        k->odrzucone++;
        c1_log(TAG, "klient %s: pierścień odrzucony", c1_dzw_klient_nazwa(k->rodzaj));
        wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_ODTWORZONO, 0, 0, 1, 0, 0, 0)); /* no stream: it ended at once */
    } else if (bezprz_gra()) {
        c1_log(TAG, "klient %s: strumień otwarty (słuchawki bezprzewodowe)", c1_dzw_klient_nazwa(k->rodzaj));
    } else if (stan_karty != C1_DZW_KARTA_JEST) {
        zamknij_strumien(k, 1); /* no card: the stream ends at once, the client hears it */
    } else {
        c1_log(TAG, "klient %s: strumień otwarty (%s, %d Hz)", c1_dzw_klient_nazwa(k->rodzaj), c1_dzw_format_nazwa(format), hz);
        czestotliwosc_dobierz(); /* 0.30.0: before the card wakes */
        if (karta_obudz() != 0 && kodek_awaria("parametry", c1_teraz()) != 0) /* 0.24.2: the stream waits for it */
            kodek_zawiodla("parametry");
        czestotliwosc_dobierz(); /* refused as it woke: the next one, before anything plays */
    }
}

/* DZWIEK_GLOSNOSC: the volume of an output or of one session. 0, or -1: not this client's to set. */
static int glosnosc_prosba(const struct klient *k, const struct c1_komunikat *m)
{
    int w = m->c != C1_DZW_WYJSCIE_BRAK ? m->c : wyjscie_teraz();
    if (!c1_dzw_klient_steruje(k->rodzaj))
        return -1;
    if (m->d != 0) { /* step 3: a session's own (no number of it in the log: only that one changed) */
        sesje[m->d].glosnosc = m->a;
        sesje[m->d].wyciszona = m->b;
        c1_log(TAG, "sesja %d: głośność %d%%%s", m->d, m->a, m->b ? ", wyciszona" : "");
        sesje_zglos(NULL);
        return 0;
    }
    if (m->a == glosnosc[w] && m->b == wyciszone[w])
        return 0;
    c1_log(TAG, "głośność %d%%%s (%s)", m->a, m->b ? ", wyciszone" : "", c1_dzw_wyjscie_nazwa(w));
    glosnosc[w] = m->a;
    wyciszone[w] = m->b;
    klienci_stan_wszystkim();
    return 0;
}

/* One valid message of a client. Returns 0, or -1 when it broke the rules (it loses its channel). */
static int od_klienta(struct klient *k, const struct c1_komunikat *m, int fd)
{
    switch (m->typ) {
    case C1_KOM_DZWIEK_OTWORZ:
        if ((m->b == C1_DZW_KIER_WYJSCIE) != (k->rodzaj == C1_DZW_KLIENT_BLUETOOTH))
            return -1;
        if (m->b == C1_DZW_KIER_WYJSCIE)
            return bezprz_otworz((int)(k - klienci), fd, m->a);
        if (m->b == C1_DZW_KIER_SLUCHA) /* 0.13.5: the microphone into its ring */
            return mikrofon_otworz((int)(k - klienci), k->rodzaj, k->strefa, k->mik_wolno, fd, m->a);
        if (k->s.pierscien != NULL || (m->c > C1_DZW_CZESTOTLIWOSC && !c1_dzw_klient_wysoka(k->rodzaj)))
            return -1; /* one stream per client; a rate of its own only with the right */
        k->zerwany = 0;
        otworz(k, fd, m->a, m->c != 0 ? m->c : C1_DZW_CZESTOTLIWOSC);
        break;
    case C1_KOM_DZWIEK_ZAPISANO:
        if (k->s.pierscien == NULL && k->zerwany)
            break; /* written before it heard that the card failed and its stream ended */
        if (k->s.pierscien == NULL || k->s.zamyka || c1_dzw_zapisano(&k->s.p, (uint32_t)m->a) != 0)
            return -1; /* more than the ring holds, or no stream: the rules broken */
        break;
    case C1_KOM_DZWIEK_ZAMKNIJ:
        if (m->b == C1_DZW_KIER_WYJSCIE) {
            bezprz_zamknij((int)(k - klienci));
            break;
        }
        if (m->b == C1_DZW_KIER_SLUCHA) {
            mikrofon_zamknij((int)(k - klienci), 1);
            break;
        }
        if (k->s.pierscien == NULL)
            break;
        if (m->a == C1_DZW_OD_RAZU || (k->s.prz == NULL && c1_dzw_czeka(&k->s.p) == 0))
            zamknij_strumien(k, 1);
        else
            k->s.zamyka = 1;
        break;
    case C1_KOM_DZWIEK_GLOSNOSC:
        return glosnosc_prosba(k, m);
    case C1_KOM_DZWIEK_KOREKTOR: { /* 0.12.3 step 2: the bands of an output */
        int r = c1_dzw_klient_steruje(k->rodzaj) ? korektor_ustaw(m, c1_teraz()) : -1;
        if (r < 0)
            return -1;
        if (r > 0)
            wyjscie_zglos(NULL, m->a, korektor_stan);
        break;
    }
    case C1_KOM_DZWIEK_SCENA: { /* 0.12.3 step 3: the scene of an output */
        int r = c1_dzw_klient_steruje(k->rodzaj) ? przestrzen_ustaw(m, c1_teraz()) : -1;
        if (r < 0)
            return -1;
        if (r == 1)
            wyjscie_zglos(NULL, m->a, przestrzen_stan);
        if (r == 2) /* step 4: an output's "Własna" */
            wyjscie_zglos(NULL, m->a - C1_DZW_SCENA_WLASNA, przestrzen_wlasna_stan);
        break;
    }
    case C1_KOM_DZWIEK_TEST: /* 0.30.0: headphones for a computer without a jack */
        if (k->rodzaj != C1_DZW_KLIENT_TEST)
            return -1;
        kontrolki_test_sluchawki(m->a);
        c1_log(TAG, "program testowy: słuchawki %s", m->a ? "podłączone" : "odłączone");
        klienci_stan_wszystkim();
        break;
    case C1_KOM_DZWIEK_MIKROFON: /* 0.13.5: who may ask what — mikrofon.c */
        return mikrofon_prosba((int)(k - klienci), k->rodzaj, m);
    default:
        return -1;
    }
    return 0;
}

static void obsluz_klienta(struct klient *k)
{
    for (int i = 0; i < 32 && k->fd >= 0; i++) { /* a flood waits its turn: the others are served too */
        struct c1_komunikat m;
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(k->fd, k->uid, C1_KIER_DO_DZWIEKU, &m, &fd);
        if (w == C1_ODB_PUSTO)
            break;
        if (w == C1_ODB_KONIEC) {
            usun_klienta(k, "kanał zamknięty");
            break;
        }
        if (w == C1_ODB_JEST && od_klienta(k, &m, fd) != 0)
            k->odrzucone = ODRZUCONE_MAKS;
        if (fd >= 0)
            close(fd); /* the ring is mapped: the descriptor is not needed */
        if (w == C1_ODB_ODRZUCONY)
            k->odrzucone++;
        if (k->odrzucone >= ODRZUCONE_MAKS)
            usun_klienta(k, "złe komunikaty");
    }
}

void klienci_nowy(const struct c1_komunikat *m, int fd)
{
    /* 0.14.0 step 1 (ADR 0066): a zone only when its row lets it play (nadzorca checks it first) — and hear only so */
    const struct c1_strefa_opis *z = m->a == C1_DZW_KLIENT_STREFA ? c1_strefa(m->c) : NULL;
    if (m->a == C1_DZW_KLIENT_STREFA && !c1_strefa_moze(z, C1_ZGODA_GLOSNIKI)) {
        c1_log(TAG, "klient %s: strefa %d bez zgody na głośniki — kanał zamknięty", c1_dzw_klient_nazwa(m->a), m->c);
        close(fd);
        return;
    }
    for (int i = 0; i < KLIENCI_MAKS; i++)
        if (klienci[i].fd < 0) {
            memset(&klienci[i], 0, sizeof klienci[i]);
            klienci[i].fd = fd;
            klienci[i].rodzaj = m->a;
            klienci[i].uid = (uid_t)m->b;
            klienci[i].strefa = m->c;
            klienci[i].mik_wolno = c1_dzw_klient_slucha(m->a) != C1_DZW_SLUCHA_NIE &&
                                   (m->a != C1_DZW_KLIENT_STREFA || (m->d == 1 && c1_strefa_moze(z, C1_ZGODA_MIKROFON)));
            /* a zone: only with the switch and its row's permission */
            c1_log(TAG, "klient %s: kanał", c1_dzw_klient_nazwa(m->a));
            wyslij(&klienci[i], stan(&klienci[i]));
            if (c1_dzw_klient_steruje(m->a)) {
                sesje_zglos(&klienci[i]);
                wyjscie_zglos(&klienci[i], C1_DZW_WYJSCIE_BRAK, korektor_stan);
                wyjscie_zglos(&klienci[i], C1_DZW_WYJSCIE_BRAK, przestrzen_stan);
                wyjscie_zglos(&klienci[i], C1_DZW_WYJSCIE_BRAK, przestrzen_wlasna_stan);
            }
            return;
        }
    c1_log(TAG, "za dużo klientów: kanał zamknięty");
    close(fd);
}


/* Each stream's period into the sum (its session at its own volume); returns the F32 samples that were not valid. */
unsigned long klienci_zmieszaj(float *suma, uint32_t ramki, int hz, int powod)
{
    unsigned long zle = 0;
    for (int i = 0; i < KLIENCI_MAKS; i++) {
        struct klient *k = &klienci[i];
        float wzm = 1.0f;
        uint32_t n;
        if (k->fd < 0 || k->s.pierscien == NULL)
            continue;
        if (k->strefa != 0) /* step 3: a session at its own volume */
            wzm = c1_dzw_wzmocnienie(sesje[k->strefa].glosnosc, sesje[k->strefa].wyciszona);
        n = strumien_okres(&k->s, suma, ramki, hz, wzm, &zle);
        if (k->strefa != 0 && n > 0)
            sesje[k->strefa].gral = c1_teraz();
        k->niezgloszone += n;
        if (k->s.dograny)
            zamknij_strumien(k, 1);
        else if (k->niezgloszone >= ZGLOS_CO) {
            wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_ODTWORZONO, 0, (int32_t)k->niezgloszone, 0, hz,
                                        k->s.hz > hz ? powod : C1_DZW_HZ_PELNA, 0));
            k->niezgloszone = 0;
        }
    }
    return zle;
}

int klienci_hz(void)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        if (klienci[i].fd >= 0 && klienci[i].s.pierscien != NULL && c1_dzw_klient_wysoka(klienci[i].rodzaj))
            return klienci[i].s.hz;
    return 0;
}

int klienci_strumienie(void)
{
    int n = 0;
    for (int i = 0; i < KLIENCI_MAKS; i++)
        n += klienci[i].fd >= 0 && klienci[i].s.pierscien != NULL;
    return n;
}

/* The card failed while it played: every stream ends (its client hears it), what is on its way is no broken rule. */
void klienci_zerwij(void)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        if (klienci[i].fd >= 0 && klienci[i].s.pierscien != NULL) {
            zamknij_strumien(&klienci[i], 1);
            klienci[i].zerwany = 1;
        }
}

void klienci_bezprzewodowe(void)
{
    if (glosnosc[C1_DZW_WYJSCIE_BLUETOOTH] < 0)
        glosnosc[C1_DZW_WYJSCIE_BLUETOOTH] = glosnosc[C1_DZW_WYJSCIE_SLUCHAWKI];
}

float klienci_wzmocnienie(int wyjscie)
{
    return c1_dzw_wzmocnienie(glosnosc[wyjscie], wyciszone[wyjscie]);
}

void klienci_start(void)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        klienci[i].fd = -1;
    for (int nr = 0; nr <= C1_STREFY_MAKS; nr++)
        sesje[nr] = (struct sesja){ C1_DZW_SESJA_START, 0, 0, -1, 0 };
}

/* The clients' channels into the poll set from pfd[0] (KLIENCI_MAKS entries; -1 for a free slot). */
void klienci_poll(struct pollfd *pfd)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        pfd[i] = (struct pollfd){ klienci[i].fd, POLLIN, 0 };
}

void klienci_obsluz(const struct pollfd *pfd)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        if (klienci[i].fd >= 0 && (pfd[i].revents & (POLLIN | POLLHUP | POLLERR)))
            obsluz_klienta(&klienci[i]);
}

/* Step 3: a session that stopped playing is said within a quarter of a second — the poll's timeout for it (or `czas`). */
int klienci_czas(int czas)
{
    for (int nr = 1; nr <= C1_STREFY_MAKS; nr++)
        if (sesje[nr].gra && (czas < 0 || czas > 250))
            czas = 250;
    return czas;
}

void klienci_sesje(void)
{
    sesje_zglos(NULL);
}
