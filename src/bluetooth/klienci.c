/* C1 bluetooth — its clients: gui (the pill on the bar), Ustawienia, the test program (C1_BT_KLIENCI). Each gets the state and
 * the whole list after a change, at most five times a second. Trust boundary: every message checked field by field with the
 * client's UID; pairing and forgetting only for a client whose row lets it. */
#include <errno.h>
#include <string.h>
#include <unistd.h>

#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "c1_teraz.h"
#include "c1_wifi.h"
#include "usluga.h"

#define CO_S 0.2
#define ODRZUCONE_MAKS 16

static struct klient {
    int fd, rodzaj;
    uid_t uid;
    int szuka, paruje;     /* it looks at the devices around; the pairing that goes on is its */
    int dluzny;            /* it has not got the last list */
    unsigned odrzucone;
} kl[KLIENCI_MAKS];
static double ostatnio;

void klienci_start(void)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        kl[i].fd = -1;
}

void klienci_zmiana(void)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        kl[i].dluzny = 1;
}

static void szukaj(void)
{
    int ktos = 0;
    for (int i = 0; i < KLIENCI_MAKS; i++)
        ktos |= kl[i].fd >= 0 && kl[i].szuka;
    karta_szukaj(ktos);
}

static void usun(struct klient *k, const char *czemu)
{
    int parowal = k->paruje;
    c1_log(TAG, "klient %s: koniec kanału (%s)", c1_bt_klient_nazwa(k->rodzaj), czemu);
    close(k->fd);
    memset(k, 0, sizeof *k);
    k->fd = -1;
    szukaj();
    if (parowal) /* nobody is left to answer the question */
        par_przerwij(NULL);
}

static int wyslij(struct klient *k, const struct c1_komunikat *m)
{
    return k->fd >= 0 && c1_kanal_wyslij(k->fd, m, sizeof *m, -1) == 0 ? 0 : -1;
}

/* A device on the list: its line and its name in two parts. */
static int urzadzenie(struct klient *k, int miejsce, const struct urz *u)
{
    uint8_t nazwa[C1_WIFI_NAZWA_MAKS];
    int32_t a1, a2, f[5];
    int bity = (urz_sparowane(u) ? C1_BT_U_SPAROWANE : 0) | (u->gotowe ? C1_BT_U_POLACZONE : 0) |
               (u->robi != ROBI_NIC ? C1_BT_U_PRACUJE : 0);
    struct c1_komunikat m;
    c1_bt_adres_do_pol(&u->adr, &a1, &a2);
    m = c1_komunikat_nowy(C1_KOM_BT_URZADZENIE, (uint32_t)miejsce, a1, a2, u->rodzaj, bity | u->wynik << 8, u->bateria);
    if (wyslij(k, &m) != 0)
        return -1;
    memset(nazwa, 0, sizeof nazwa);
    memcpy(nazwa, u->nazwa, strlen(u->nazwa));
    for (int cz = 0; cz < 2; cz++) {
        c1_wifi_nazwa_do_pol(nazwa, cz, f);
        m = c1_komunikat_nowy(C1_KOM_BT_NAZWA, (uint32_t)(2 * miejsce + cz), f[0], f[1], f[2], f[3], f[4]);
        if (wyslij(k, &m) != 0)
            return -1;
    }
    return 0;
}

/* The state and the list: the remembered devices first. 0, or -1: no room in the channel now. */
static int wszystko(struct klient *k)
{
    struct urz *u;
    const struct urz *po[C1_BT_LISTA_MAKS];
    int n = urz_wszystkie(&u), ile = 0, polaczone = 0;
    struct c1_komunikat m;
    for (int sparowane = 1; sparowane >= 0; sparowane--)
        for (int i = 0; i < n; i++)
            if (u[i].jest && u[i].obslugiwane && urz_sparowane(&u[i]) == sparowane) {
                po[ile++] = &u[i];
                polaczone += u[i].gotowe;
            }
    m = c1_komunikat_nowy(C1_KOM_BT_STAN, 0, karta_stan(), karta_szuka(), ile, polaczone, 0);
    if (wyslij(k, &m) != 0)
        return -1;
    for (int i = 0; i < ile; i++)
        if (urzadzenie(k, i, po[i]) != 0)
            return -1;
    return 0;
}

void klienci_pytanie(const struct c1_komunikat *m)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        if (kl[i].fd >= 0 && c1_bt_klient_paruje(kl[i].rodzaj))
            (void)wyslij(&kl[i], m);
}

void klienci_nowy(const struct c1_komunikat *m, int fd)
{
    struct c1_komunikat p;
    struct klient *k = NULL;
    for (int i = 0; i < KLIENCI_MAKS; i++) {
        if (kl[i].fd >= 0 && kl[i].rodzaj == m->a) /* it started again: its old channel is dead */
            usun(&kl[i], "nowy kanał");
        if (kl[i].fd < 0 && k == NULL)
            k = &kl[i];
    }
    if (k == NULL) {
        c1_log(TAG, "za dużo klientów: kanał zamknięty");
        close(fd);
        return;
    }
    memset(k, 0, sizeof *k);
    k->fd = fd;
    k->rodzaj = m->a;
    k->uid = (uid_t)m->b;
    k->dluzny = 1;
    if (c1_bt_klient_paruje(k->rodzaj) && par_pytanie(&p))
        (void)wyslij(k, &p);
}

/* A message of client k: 0, or -1 when it may not ask that. */
static int od_klienta(struct klient *k, const struct c1_komunikat *m)
{
    struct c1_bt_adres a;
    int paruje = c1_bt_klient_paruje(k->rodzaj);
    if (m->typ == C1_KOM_BT_USTAW && m->a == C1_BT_CO_WLACZ) {
        karta_wlacz(m->b);
        return 0;
    }
    if (!paruje && (m->typ != C1_KOM_BT_DZIALAJ || (m->c != C1_BT_D_POLACZ && m->c != C1_BT_D_ROZLACZ)))
        return -1;
    if (m->typ == C1_KOM_BT_USTAW) {
        k->szuka = m->b;
        szukaj();
    } else if (m->typ == C1_KOM_BT_ODPOWIEDZ) {
        par_odpowiedz(m->obiekt, m->a);
    } else if (m->typ == C1_KOM_BT_DZIALAJ && c1_bt_adres_z_pol(m->a, m->b, &a) == 0) {
        urz_dzialaj(&a, m->c);
        if (m->c == C1_BT_D_PAROWANIE)
            k->paruje = par_trwa(&a);
    }
    return 0;
}

int klienci_poll(struct pollfd *p)
{
    for (int i = 0; i < KLIENCI_MAKS; i++)
        p[i] = (struct pollfd){ kl[i].fd, POLLIN, 0 };
    return KLIENCI_MAKS;
}

void klienci_obsluz(const struct pollfd *p)
{
    for (int i = 0; i < KLIENCI_MAKS; i++) {
        struct klient *k = &kl[i];
        for (int j = 0; j < 8 && k->fd >= 0 && p[i].fd == k->fd && p[i].revents; j++) {
            struct c1_komunikat m;
            int fd = -1;
            enum c1_odbior_wynik w = c1_odbierz_komunikat(k->fd, k->uid, C1_KIER_DO_BLUETOOTH, &m, &fd);
            if (fd >= 0)
                close(fd);
            if (w == C1_ODB_PUSTO)
                break;
            if (w == C1_ODB_KONIEC) {
                usun(k, "zamknięty");
                break;
            }
            if (w != C1_ODB_JEST || od_klienta(k, &m) != 0)
                k->odrzucone++;
            if (k->odrzucone >= ODRZUCONE_MAKS)
                usun(k, "złe komunikaty");
        }
    }
}

double klienci_czas(double t)
{
    int czeka = 0;
    for (int i = 0; i < KLIENCI_MAKS; i++)
        czeka |= kl[i].fd >= 0 && kl[i].dluzny;
    if (!czeka)
        return 0;
    if (t < ostatnio + CO_S)
        return ostatnio + CO_S;
    ostatnio = t;
    for (int i = 0; i < KLIENCI_MAKS; i++)
        if (kl[i].fd >= 0 && kl[i].dluzny) {
            kl[i].dluzny = wszystko(&kl[i]) != 0;
            czeka = 0;
        }
    for (int i = 0; i < KLIENCI_MAKS; i++)
        czeka |= kl[i].fd >= 0 && kl[i].dluzny;
    return czeka ? t + CO_S : 0;
}
