/* C1 przybornik — a client of the sound service (0.12.0 step 2): see c1_dzwiek_klient.h. Moved here from gui/dzwiek.c
 * (step 1) when Ustawienia → Dźwięk became the second steering client: one way to the service for both. */
#include "c1_dzwiek_klient.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_odbior.h"
#include "c1_rysuj.h"
#include "c1_uslugi.h"

static void wyslij(struct c1_dzw_polaczenie *k, struct c1_komunikat m)
{
    if (k->fd >= 0 && c1_kanal_wyslij(k->fd, &m, sizeof m, -1) != 0 && errno != EPIPE) /* it ended: a new one comes */
        c1_log(k->tag, "dźwięk: wysłanie nieudane: %s", strerror(errno));
}

void c1_dzwk_kanal(struct c1_dzw_polaczenie *k, int fd)
{
    int nowy = fcntl(fd, F_DUPFD_CLOEXEC, 0);
    if (nowy < 0)
        return;
    if (k->fd >= 0)
        close(k->fd);
    k->fd = nowy;
    k->gra = 0;
    for (int nr = 0; nr <= C1_STREFY_MAKS; nr++)
        k->sesje[nr] = (struct c1_dzw_sesja){ 0, C1_DZW_SESJA_START, 0, 0 };
    c1_log(k->tag, "dźwięk: kanał do usługi dźwięku");
    if (k->mik_slucha) /* 0.13.5: a new service — we watch the level again */
        wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_MIKROFON, 0, C1_DZW_MIK_POZIOM, 1, 0, 0, 0));
}

void c1_dzwk_glosnosc(struct c1_dzw_polaczenie *k, int glosnosc, int wyciszone, int wyjscie)
{
    glosnosc = glosnosc < 0 ? 0 : glosnosc > C1_DZW_GLOSNOSC_MAKS ? C1_DZW_GLOSNOSC_MAKS : glosnosc;
    if (wyjscie == C1_DZW_WYJSCIE_BRAK || wyjscie == k->wyjscie) {
        k->glosnosc = glosnosc;
        k->wyciszone = wyciszone;
    }
    wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_GLOSNOSC, 0, glosnosc, wyciszone != 0, wyjscie, 0, 0));
}

void c1_dzwk_sesja(struct c1_dzw_polaczenie *k, int nr, int glosnosc, int wyciszona)
{
    if (nr < 1 || nr > C1_STREFY_MAKS)
        return;
    glosnosc = glosnosc < 0 ? 0 : glosnosc > C1_DZW_GLOSNOSC_MAKS ? C1_DZW_GLOSNOSC_MAKS : glosnosc;
    k->sesje[nr].glosnosc = glosnosc;
    k->sesje[nr].wyciszona = wyciszona != 0;
    wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_GLOSNOSC, 0, glosnosc, wyciszona != 0, 0, nr, 0));
}

void c1_dzwk_korektor(struct c1_dzw_polaczenie *k, int wyjscie, const int8_t pasma[C1_KOR_PASMA_N])
{
    int32_t f[3];
    if (wyjscie < C1_DZW_WYJSCIE_GLOSNIKI || wyjscie > C1_DZW_WYJSCIE_MAKS)
        return;
    memcpy(k->korektor[wyjscie], pasma, C1_KOR_PASMA_N);
    c1_kor_do_pol(pasma, f);
    wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_KOREKTOR, 0, wyjscie, f[0], f[1], f[2], 0));
}

static void scena_do(struct c1_dzw_polaczenie *k, int a, const struct c1_prz_scena *s)
{
    int32_t f[4];
    c1_prz_do_pol(s, f);
    wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_SCENA, 0, a, f[0], f[1], f[2], f[3]));
}

void c1_dzwk_scena(struct c1_dzw_polaczenie *k, int wyjscie, const struct c1_prz_scena *s)
{
    if (wyjscie < C1_DZW_WYJSCIE_GLOSNIKI || wyjscie > C1_DZW_WYJSCIE_MAKS)
        return;
    k->scena[wyjscie] = *s;
    scena_do(k, wyjscie, s);
}

void c1_dzwk_scena_wlasna(struct c1_dzw_polaczenie *k, int wyjscie, const struct c1_prz_scena *s)
{
    if (wyjscie < C1_DZW_WYJSCIE_GLOSNIKI || wyjscie > C1_DZW_WYJSCIE_MAKS)
        return;
    k->wlasna[wyjscie] = *s;
    scena_do(k, C1_DZW_SCENA_WLASNA + wyjscie, s);
}

static uint32_t dlugosc(const struct c1_dzw_polaczenie *k)
{
    return k->proba == C1_DZWK_SCENA_PROBA ? C1_PRZ_PROBA_RAMKI : C1_DZW_PROBA_RAMKI;
}

/* The sample into the ring as far as it is free; at its end: close after it plays. */
static void dopisz(struct c1_dzw_polaczenie *k)
{
    while (k->wolne > 0 && k->poz < dlugosc(k)) {
        uint32_t od = k->zapisane % C1_DZW_PIERSCIEN, n = k->wolne;
        int16_t *cel = k->pierscien + (size_t)od * C1_DZW_KANALY;
        if (n > C1_DZW_PIERSCIEN - od)
            n = C1_DZW_PIERSCIEN - od;
        n = k->proba == C1_DZWK_SCENA_PROBA ? c1_prz_proba(&k->scena_proba, cel, n) : c1_dzw_proba(cel, k->poz, n);
        if (n == 0)
            break;
        k->poz += n;
        k->zapisane += n;
        k->wolne -= n;
        wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_ZAPISANO, 0, (int32_t)n, 0, 0, 0, 0));
    }
    if (k->poz >= dlugosc(k) && !k->zamknieto) {
        wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_ZAMKNIJ, 0, C1_DZW_PO_ODEGRANIU, 0, 0, 0, 0));
        k->zamknieto = 1;
    }
}

static int zrob_pierscien(struct c1_dzw_polaczenie *k)
{
    void *m;
    if (k->pierscien != NULL)
        return 0;
    k->pierscien_fd = c1_memfd_nowy("c1-dzwiek");
    if (k->pierscien_fd < 0 || ftruncate(k->pierscien_fd, C1_DZW_PIERSCIEN_BAJTY) != 0 ||
        fcntl(k->pierscien_fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_SEAL) != 0)
        return -1;
    m = mmap(NULL, C1_DZW_PIERSCIEN_BAJTY, PROT_READ | PROT_WRITE, MAP_SHARED, k->pierscien_fd, 0);
    if (m == MAP_FAILED)
        return -1;
    k->pierscien = m;
    return 0;
}

int c1_dzwk_proba(struct c1_dzw_polaczenie *k, int ktora)
{
    struct c1_komunikat m = c1_komunikat_nowy(C1_KOM_DZWIEK_OTWORZ, 0, 0, 0, 0, 0, 0);
    if (k->fd < 0 || k->karta != C1_DZW_KARTA_JEST || k->gra)
        return -1;
    if (zrob_pierscien(k) != 0) {
        c1_log(k->tag, "dźwięk: pierścień: %s", strerror(errno));
        return -1;
    }
    if (c1_kanal_wyslij(k->fd, &m, sizeof m, k->pierscien_fd) != 0)
        return -1;
    k->gra = 1;
    k->zamknieto = 0;
    k->zapisane = k->poz = 0;
    k->wolne = C1_DZW_PIERSCIEN;
    k->proba = ktora == C1_DZWK_SCENA_PROBA ? C1_DZWK_SCENA_PROBA : C1_DZWK_NUTY;
    if (k->proba == C1_DZWK_SCENA_PROBA)
        c1_prz_proba_start(&k->scena_proba);
    c1_log(k->tag, "%s: start (głośność %d%%%s)", k->proba == C1_DZWK_SCENA_PROBA ? "posłuchaj" : "próba", k->glosnosc,
           k->wyciszone ? ", wyciszone" : "");
    dopisz(k);
    return 0;
}

int c1_dzwk_proba_pasmo(const struct c1_dzw_polaczenie *k)
{
    uint32_t w_pierscieniu = C1_DZW_PIERSCIEN - k->wolne; /* written, not taken yet */
    if (!k->gra || k->proba != C1_DZWK_SCENA_PROBA)
        return -1;
    return c1_prz_proba_pasmo(k->poz > w_pierscieniu ? k->poz - w_pierscieniu : 0);
}

void c1_dzwk_mikrofon(struct c1_dzw_polaczenie *k, int poziom, int wyciszony)
{
    poziom = poziom < 0 ? 0 : poziom > C1_DZW_GLOSNOSC_MAKS ? C1_DZW_GLOSNOSC_MAKS : poziom;
    k->mik.poziom = poziom;
    k->mik.wyciszony = wyciszony != 0;
    wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_MIKROFON, 0, C1_DZW_MIK_USTAW, poziom, wyciszony != 0, 0, 0));
}

void c1_dzwk_mik_sesja(struct c1_dzw_polaczenie *k, int nr, int wyciszony)
{
    if (nr < 1 || nr > C1_STREFY_MAKS)
        return;
    k->sesje[nr].mik = (k->sesje[nr].mik & ~C1_DZW_SES_MIK_WYCISZONY) | (wyciszony ? C1_DZW_SES_MIK_WYCISZONY : 0);
    wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_MIKROFON, 0, C1_DZW_MIK_SESJA, nr, wyciszony != 0, 0, 0));
}

void c1_dzwk_mik_sluchaj(struct c1_dzw_polaczenie *k, int tak)
{
    if ((k->mik_slucha != 0) == (tak != 0))
        return;
    k->mik_slucha = tak != 0;
    k->mik_poziom = 0;
    c1_log(k->tag, "mikrofon: %s", tak ? "słucham poziomu" : "nie słucham");
    wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_MIKROFON, 0, C1_DZW_MIK_POZIOM, tak != 0, 0, 0, 0));
}

void c1_dzwk_mik_wstrzymaj(struct c1_dzw_polaczenie *k, int tak)
{
    wyslij(k, c1_komunikat_nowy(C1_KOM_DZWIEK_MIKROFON, 0, C1_DZW_MIK_WSTRZYMAJ, tak != 0, 0, 0, 0));
}

int c1_dzwk_mik_slucha(const struct c1_dzw_polaczenie *k)
{
    if (k->mik.slucha_c1)
        return 1;
    for (int nr = 1; nr <= C1_STREFY_MAKS; nr++)
        if (k->sesje[nr].mik & C1_DZW_SES_SLUCHA)
            return 1;
    return 0;
}

/* DZWIEK_STAN e (0.13.5): the microphone — C1_DZWK_MIKROFON when it changed */
static int stan_mikrofonu(struct c1_dzw_polaczenie *k, int32_t e)
{
    struct c1_dzw_mik m;
    if (c1_dzw_mik_z_pola(e, &m) != 0 || memcmp(&m, &k->mik, sizeof m) == 0)
        return 0;
    if (m.zrodlo != k->mik.zrodlo || m.slucha_c1 != k->mik.slucha_c1 || m.wstrzymany != k->mik.wstrzymany)
        c1_log(k->tag, "mikrofon: %s%s%s", m.zrodlo ? c1_dzw_zrodlo_nazwa(m.zrodlo) : "brak",
               m.slucha_c1 ? ", C1 słucha" : "", m.wstrzymany ? ", wstrzymany" : "");
    k->mik = m;
    return C1_DZWK_MIKROFON;
}

static int stan(struct c1_dzw_polaczenie *k, const struct c1_komunikat *m)
{
    int r = stan_mikrofonu(k, m->e);
    if (m->a == k->karta && m->b == k->glosnosc && m->c == k->wyciszone && m->d == k->wyjscie)
        return r;
    c1_log(k->tag, "dźwięk: karta %d, głośność %d%%%s, wyjście %d", m->a, m->b, m->c ? ", wyciszone" : "", m->d);
    k->karta = m->a;
    k->glosnosc = m->b;
    k->wyciszone = m->c;
    k->wyjscie = m->d;
    return r | C1_DZWK_STAN;
}

int c1_dzwk_odbierz(struct c1_dzw_polaczenie *k)
{
    int r = 0;
    for (int i = 0; i < 32 && k->fd >= 0; i++) {
        struct c1_komunikat m;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(k->fd, C1_UID_DZWIEK, C1_KIER_OD_DZWIEKU, &m, NULL);
        if (w == C1_ODB_PUSTO)
            break;
        if (w == C1_ODB_KONIEC) { /* the service ended: nadzorca gives a new channel with the new one */
            close(k->fd);
            k->fd = -1;
            k->gra = 0;
            return r | C1_DZWK_KONIEC | C1_DZWK_PROBA;
        }
        if (w != C1_ODB_JEST)
            continue;
        if (m.typ == C1_KOM_DZWIEK_STAN) {
            r |= stan(k, &m);
        } else if (m.typ == C1_KOM_DZWIEK_SESJA) { /* step 3 (numbers only: no session's name in the log) */
            k->sesje[m.a] = (struct c1_dzw_sesja){ m.b, m.c, m.d, m.e };
            r |= C1_DZWK_SESJE;
        } else if (m.typ == C1_KOM_DZWIEK_KOREKTOR) { /* 0.12.3 step 2 (checked: c1_kom_dzwiek.c) */
            int32_t f[3] = { m.b, m.c, m.d };
            int8_t p[C1_KOR_PASMA_N];
            if (c1_kor_z_pol(f, p) == 0) { /* every one: gui learns that the service has its remembered bands */
                memcpy(k->korektor[m.a], p, sizeof p);
                r |= C1_DZWK_KOREKTOR;
            }
        } else if (m.typ == C1_KOM_DZWIEK_SCENA) { /* 0.12.3 step 3 (checked: c1_kom_dzwiek.c) */
            int32_t f[4] = { m.b, m.c, m.d, m.e };
            struct c1_prz_scena s;
            if (c1_prz_z_pol(f, &s) == 0) {
                if (m.a > C1_DZW_SCENA_WLASNA) /* step 4: an output's "Własna" */
                    k->wlasna[m.a - C1_DZW_SCENA_WLASNA] = s;
                else
                    k->scena[m.a] = s;
                r |= C1_DZWK_SCENA;
            }
        } else if (m.typ == C1_KOM_DZWIEK_NAGRANO && k->mik_slucha) { /* 0.13.5: the level only (we have no ring) */
            k->mik_poziom = m.b ? 0 : m.c;
            if (m.b) {
                k->mik_slucha = 0;
                c1_log(k->tag, "mikrofon: usługa nie daje poziomu");
            }
            r |= C1_DZWK_POZIOM;
        } else if (m.typ == C1_KOM_DZWIEK_ODTWORZONO && k->gra) {
            k->wolne += (uint32_t)m.a;
            r |= C1_DZWK_GRA;
            if (m.b) {
                k->gra = 0;
                c1_log(k->tag, "%s: %s", k->proba == C1_DZWK_SCENA_PROBA ? "posłuchaj" : "próba",
                       k->poz >= dlugosc(k) ? "zagrana" : "przerwana");
                r |= C1_DZWK_PROBA;
            } else {
                dopisz(k);
            }
        }
    }
    return r;
}

int c1_dzwk_ikona(const struct c1_dzw_polaczenie *k)
{
    if (k->karta == C1_DZW_KARTA_JEST && (k->wyciszone || k->glosnosc == 0))
        return C1_IK_GLOSNIK_WYCISZONY;
    return k->karta == C1_DZW_KARTA_JEST && k->glosnosc < 50 ? C1_IK_GLOSNIK_CICHO : C1_IK_GLOSNIK;
}
