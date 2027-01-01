/* C1 siec — the address from the router (DHCP) for the card with a cable (0.9.0 step 6, ADR 0039).
 *
 * Job: when nadzorca says a cable is in (SIEC_KABEL with a packet socket on that card), ask the router for an address
 * (DHCP: DISCOVER, OFFER, REQUEST, ACK), ask nadzorca to set it (SIEC_ADRES), renew the lease in time, and start again
 * when the router says no or the lease ends. When the cable is out (SIEC_ROZLACZONO), forget everything. With the
 * address: the clock from the internet (0.9.0 step 8, zegar.c — several time servers that must agree). Wi-Fi (0.9.1
 * step 1, lista.c and wifi.c): what the Wi-Fi card heard (from nadzorca, in a sealed memfd) → the list of networks.
 *
 * Trust boundary: everything that comes from the network is untrusted — every packet is checked field by field
 * (dhcp.c: c1_dhcp_czytaj; host test and fuzzing) before anything uses it. The service has no privileges: no socket of
 * its own (seccomp), only the packet socket nadzorca opened, with a filter nadzorca set and locked (IPv4, UDP to port
 * 68). It cannot set an address: nadzorca does, after checking it (c1_siec_adres_dobry). It never logs an address.
 * Channels: fd 3 = nadzorca (KANAL_SIECI; we check that UID 0 sends), fd of the packet socket from SIEC_KABEL, up to
 * C1_SIEC_ZRODLA_MAKS UDP sockets to time servers from SIEC_GNIAZDO (one round at a time); 0.9.1 step 2: fd 4 =
 * skarbiec (the remembered networks), the EAPOL socket from SIEC_WIFI_ZDARZENIE, Ustawienia's channel from
 * SIEC_USTAWIENIA (polacz.c, wybor.c, skarb.c).
 * Documentation: docs/komponenty/siec.md. */
#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>

#include <linux/if_ether.h>
#include <linux/if_packet.h>

#include "dhcp.h"
#include "c1_kanal.h"
#include "c1_klatka.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "c1_siec.h"
#include "c1_teraz.h"
#include "klient.h"
#include "usluga.h"

struct c1_dhcp_klient klient;
static int pakiety = -1;       /* the packet socket on the card (from SIEC_KABEL), -1 */
static uint32_t karta;         /* its kernel number */
static unsigned odrzucone;     /* packets rejected since the last log line */
static int ostatni_powod;
static double nastepny_wpis;   /* the log of rejected packets at most every 5 s */
static int brak_odpowiedzi_zapisany;

void do_nadzorcy(enum c1_komunikat_typ typ, int32_t a, int32_t b, int32_t c, int32_t d)
{
    struct c1_komunikat k = c1_komunikat_nowy(typ, karta, a, b, c, d, 0);
    if (typ == C1_KOM_SIEC_ADRES)
        k.e = (int32_t)klient.dns; /* 0.10.0 step 2: the DNS server from the router (0: none) */
    if (c1_kanal_wyslij(NADZORCA, &k, sizeof k, -1) != 0)
        c1_koniec(TAG, "kanał do nadzorcy: %s", strerror(errno));
}

static void wyslij_zapytanie(void)
{
    uint8_t bufor[C1_DHCP_PAKIET_MAKS];
    size_t n = c1_dhcp_buduj(&klient.zapytanie, bufor, sizeof bufor);
    struct sockaddr_ll cel;
    if (n == 0 || pakiety < 0)
        return;
    memset(&cel, 0, sizeof cel);
    cel.sll_family = AF_PACKET;
    cel.sll_protocol = htons(ETH_P_IP);
    cel.sll_ifindex = (int)karta;
    cel.sll_halen = 6;
    if (klient.do_serwera)
        memcpy(cel.sll_addr, klient.serwer_mac, 6);
    else
        memset(cel.sll_addr, 0xff, 6);
    if (sendto(pakiety, bufor, n, 0, (const struct sockaddr *)&cel, sizeof cel) != (ssize_t)n)
        c1_log(TAG, "wysłanie zapytania DHCP: %s", strerror(errno));
}

/* What the client asked for after a packet or a timer. */
static void wykonaj(int akcje, int przed)
{
    if (akcje & C1_DHCP_A_ZWOLNIJ) {
        c1_log(TAG, "dzierżawa adresu skończona albo router odmówił — oddaję adres, pytam od nowa");
        do_nadzorcy(C1_KOM_SIEC_ZWOLNIJ, 0, 0, 0, 0);
        zegar_stop();
    }
    if (akcje & C1_DHCP_A_USTAW)
        do_nadzorcy(C1_KOM_SIEC_ADRES, (int32_t)klient.adres, klient.prefiks, (int32_t)klient.router,
                    (int32_t)klient.dzierzawa);
    else if (przed != C1_DHCP_ZWIAZANY && klient.stan == C1_DHCP_ZWIAZANY)
        c1_log(TAG, "dzierżawa odnowiona (%u s)", (unsigned)klient.dzierzawa);
    if (przed == C1_DHCP_WYBOR && klient.stan == C1_DHCP_ZADANIE)
        c1_log(TAG, "router proponuje adres — proszę o niego");
    if (akcje & C1_DHCP_A_WYSLIJ)
        wyslij_zapytanie();
    if (klient.stan == C1_DHCP_WYBOR && klient.proby == 3 && !brak_odpowiedzi_zapisany) {
        c1_log(TAG, "router nie odpowiada (4 zapytania) — pytam dalej co %.0f s", C1_DHCP_ODSTEP_MAKS);
        brak_odpowiedzi_zapisany = 1;
    }
}

static void kabel(const struct c1_komunikat *k, int fd)
{
    uint8_t mac[6];
    uint64_t ziarno = 0;
    if (pakiety >= 0)
        close(pakiety);
    pakiety = fd;
    karta = k->obiekt;
    c1_siec_mac_z_pol(k->a, k->b, mac);
    if (getrandom(&ziarno, sizeof ziarno, 0) != (ssize_t)sizeof ziarno)
        c1_koniec(TAG, "getrandom: %s", strerror(errno));
    brak_odpowiedzi_zapisany = 0;
    c1_log(TAG, "kabel albo Wi-Fi gotowe (karta %u) — pytam router o adres (DHCP)", (unsigned)karta);
    wykonaj(c1_dhcp_start(&klient, mac, ziarno, c1_teraz()), C1_DHCP_BEZ_KABLA);
}

static void z_nadzorcy(void)
{
    int i;
    for (i = 0; i < 8; i++) {
        struct c1_komunikat k;
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(NADZORCA, 0, C1_KIER_OD_NADZORCY, &k, &fd);
        if (w == C1_ODB_PUSTO)
            return;
        if (w == C1_ODB_KONIEC)
            c1_koniec(TAG, "nadzorca zamknął kanał");
        if (w != C1_ODB_JEST) {
            c1_log(TAG, "odrzucono komunikat od nadzorcy");
            continue;
        }
        if (k.typ == C1_KOM_SIEC_KABEL) {
            kabel(&k, fd);
        } else if (k.typ == C1_KOM_SIEC_ROZLACZONO && k.obiekt == karta) {
            c1_log(TAG, "%s — bez adresu", k.a == C1_SIEC_KABEL_WYJETY ? "kabel odłączony" : k.a == C1_SIEC_KARTA_ZNIKNELA ?
                   "karta zniknęła" : "Wi-Fi rozłączone albo kabel ma pierwszeństwo");
            c1_dhcp_stop(&klient);
            zegar_stop();
            if (pakiety >= 0)
                close(pakiety);
            pakiety = -1;
        } else if (k.typ == C1_KOM_SIEC_WYNIK && k.obiekt == karta && k.a == C1_KOM_SIEC_ADRES) {
            if (k.b == 0)
                c1_log(TAG, "połączono: adres od routera ustawiony (dzierżawa %u s)", (unsigned)klient.dzierzawa);
            else
                c1_log(TAG, "nadzorca nie ustawił adresu (wynik %d)", k.b);
            if (k.b == 0)
                zegar_polaczono();
        } else if (k.typ == C1_KOM_SIEC_WYNIK && k.obiekt == karta && k.a == C1_KOM_SIEC_ZEGAR) {
            c1_log(TAG, "czas: %s", k.b == 0 ? "nadzorca ustawił zegar" : "nadzorca nie ustawił zegara");
            if (k.b != 0)
                zegar_odrzucony();
        } else if (k.typ == C1_KOM_SIEC_GNIAZDO && k.obiekt == karta) {
            zegar_gniazdo(&k, fd);
            fd = -1;
        } else if (k.typ == C1_KOM_SIEC_WIFI_WYNIKI) {
            wifi_wyniki(&k, fd); /* 0.9.1: the networks around (lista.c) */
            fd = -1;
        } else if (k.typ == C1_KOM_SIEC_WIFI_ZDARZENIE || k.typ == C1_KOM_SIEC_WIFI_RADIO ||
                   k.typ == C1_KOM_SIEC_USTAWIENIA || k.typ == C1_KOM_SIEC_WIFI_EAPOL) {
            polacz_od_nadzorcy(&k, fd); /* 0.9.1 step 2: joining a network (polacz.c) */
            fd = -1;
        }
        if (fd >= 0 && k.typ != C1_KOM_SIEC_KABEL)
            close(fd);
    }
}

static void z_sieci(void)
{
    int i;
    for (i = 0; i < 16 && pakiety >= 0; i++) {
        uint8_t bufor[2048];
        struct sockaddr_ll od;
        socklen_t dl = sizeof od;
        struct c1_dhcp_odpowiedz o;
        ssize_t n = recvfrom(pakiety, bufor, sizeof bufor, MSG_DONTWAIT | MSG_TRUNC, (struct sockaddr *)&od, &dl);
        int r, przed = klient.stan;
        if (n < 0)
            return;
        if ((size_t)n > sizeof bufor || dl < sizeof od || od.sll_halen != 6 || od.sll_pkttype == PACKET_OUTGOING) {
            odrzucone++;
            ostatni_powod = C1_DHCP_ZLY_IP;
            continue;
        }
        r = c1_dhcp_czytaj(bufor, (size_t)n, klient.xid, klient.mac, &o);
        if (r < 0) {
            odrzucone++;
            ostatni_powod = r;
            continue;
        }
        wykonaj(c1_dhcp_odebrano(&klient, &o, od.sll_addr, c1_teraz()), przed);
    }
}

int main(void)
{
    c1_klatka_w_usludze(TAG);
    c1_log(TAG, "usługa sieci gotowa — czekam na kartę z kablem");
    for (;;) {
        struct pollfd p[5 + C1_SIEC_ZRODLA_MAKS] = { { NADZORCA, POLLIN, 0 }, { pakiety, POLLIN, 0 } };
        double t = c1_teraz(), zegar = zegar_czas(t), wifi[2] = { polacz_czas(t), skarb_czas(t) };
        int czas = -1, n_zegar, i;
        polacz_poll(&p[2]); /* 0.9.1 step 2: the EAPOL socket, Ustawienia's channel, skarbiec */
        ustawienia_poll(&p[3]);
        skarb_poll(&p[4]);
        n_zegar = zegar_poll(p + 5, C1_SIEC_ZRODLA_MAKS);
        if (klient.nastepny > 0)
            czas = klient.nastepny <= t ? 0 : (int)((klient.nastepny - t) * 1000.0) + 1;
        if (zegar > 0 && (czas < 0 || (zegar - t) * 1000.0 < czas))
            czas = zegar <= t ? 0 : (int)((zegar - t) * 1000.0) + 1;
        for (i = 0; i < 2; i++)
            if (wifi[i] > 0 && (czas < 0 || (wifi[i] - t) * 1000.0 < czas))
                czas = wifi[i] <= t ? 0 : (int)((wifi[i] - t) * 1000.0) + 1;
        if (odrzucone > 0 && (czas < 0 || czas > 5000))
            czas = 5000;
        if (poll(p, (nfds_t)(5 + n_zegar), czas) < 0 && errno != EINTR)
            c1_koniec(TAG, "poll: %s", strerror(errno));
        if (p[0].revents)
            z_nadzorcy();
        if (pakiety >= 0 && p[1].revents)
            z_sieci();
        polacz_odbierz(&p[2]);
        ustawienia_odbierz(&p[3]);
        skarb_odbierz(&p[4]);
        zegar_odbierz(p + 5, n_zegar);
        t = c1_teraz();
        if (klient.stan != C1_DHCP_BEZ_KABLA) {
            int przed = klient.stan;
            wykonaj(c1_dhcp_czas(&klient, t), przed);
        }
        if (odrzucone > 0 && t >= nastepny_wpis) {
            c1_log(TAG, "odrzucone pakiety z sieci: %u (ostatni: %s)", odrzucone, c1_dhcp_powod(ostatni_powod));
            odrzucone = 0;
            nastepny_wpis = t + 5.0;
        }
    }
}
