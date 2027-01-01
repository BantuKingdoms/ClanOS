/* C1 Sklep — native application (0.14.0 step 2a, ADR 0066 pkt 5; the owner's D1: A — its own window, D2: B, D3: A):
 * the applications from the Sklep — each a row of C1_STREFY in C1's own code (its name, colour, icon, permissions,
 * memory: c1_uslugi.h), only its image comes from the network. The window shows what nadzorca says of each (fd 4,
 * KANAL_SKLEPU: SKLEP_STAN — not in the catalog, waiting, to install, needs a newer C1, downloading, installed,
 * removing; SKLEP_KATALOG — the catalog; SKLEP_WERSJA — its own versions, 0.25.0) and asks for two things on the user's
 * click (URUCHOM_STREFE c = INSTALUJ / USUN, d = 1: the data too; c = 0: open it). It never sees the catalog's bytes,
 * an image, an address or a path; installing, checking and removing are nadzorca's (sklep.c, sklep_katalog.c).
 * Sandbox: UID 209, the base of the applications. Documentation: docs/komponenty/aplikacje.md, docs/komponenty/sklep.md. */
#include <linux/input-event-codes.h>
#include <string.h>

#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "sklep.h"

struct c1_apl apl;
struct sklep_stan stany[C1_STREFY_MAKS + 1];
struct sklep_wersje wersje[C1_STREFY_MAKS + 1];
int32_t katalog, siec;
int wybrana, pytanie, najechany = -1;

static void do_nadzorcy(int nr, int c, int d)
{
    struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_URUCHOM_STREFE, 0, nr, 0, c, d, 0);
    if (c1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        c1_log(TAG, "prośba do nadzorcy nie wysłana");
}

/* The chosen tile still there (an application gone from the catalog leaves its place): else the first one. */
static void wybor(void)
{
    int nr[C1_STREFY_MAKS + 1], n = widok_kafelki(nr);
    for (int i = 0; i < n; i++)
        if (nr[i] == wybrana)
            return;
    wybrana = n > 0 ? nr[0] : 0;
    pytanie = PYT_BRAK;
}

static void odbierz(void)
{
    int zmiana = 0;
    for (int i = 0; i < 64; i++) {
        struct c1_komunikat k;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(FD_NADZORCA, 0, C1_KIER_OD_NADZORCY, &k, NULL);
        if (w == C1_ODB_PUSTO)
            break;
        if (w == C1_ODB_KONIEC)
            c1_koniec(TAG, "nadzorca zamknął kanał");
        if (w != C1_ODB_JEST ||
            (k.typ != C1_KOM_SKLEP_STAN && k.typ != C1_KOM_SKLEP_KATALOG && k.typ != C1_KOM_SKLEP_WERSJA))
            continue;
        if (k.typ == C1_KOM_SKLEP_KATALOG) {
            katalog = k.a, siec = k.b;
        } else if (k.typ == C1_KOM_SKLEP_WERSJA) { /* a zone from the Sklep, versions up to 0xffffff (checked) */
            wersje[k.a] = (struct sklep_wersje){ (uint32_t)k.b, (uint32_t)k.c };
        } else { /* a zone from the Sklep (checked) */
            struct sklep_stan *s = &stany[k.a];
            if (s->stan != k.b || !s->znany)
                c1_log(TAG, "aplikacja %d: stan %d", (int)k.a, (int)k.b);
            *s = (struct sklep_stan){ 1, k.b, k.c, k.d, k.e };
        }
        zmiana = 1;
    }
    if (zmiana) {
        wybor();
        c1_apl_odswiez(&apl);
    }
}

static void zainstaluj(void)
{
    c1_log(TAG, "zainstaluj aplikację %d", wybrana);
    do_nadzorcy(wybrana, C1_STREFA_INSTALUJ, 0);
}

static void klik_pytania(int co)
{
    int dane = 0, tak = pytania_klik(co, &dane);
    if (tak == PYT_INSTALUJ) {
        zainstaluj();
    } else if (tak == PYT_USUN) {
        c1_log(TAG, "usuń aplikację %d%s", wybrana, dane ? " z jej danymi" : "");
        do_nadzorcy(wybrana, C1_STREFA_USUN, dane);
    }
}

static void klik(int co)
{
    int nr[C1_STREFY_MAKS + 1], n = widok_kafelki(nr);
    if (pytanie) {
        klik_pytania(co);
    } else if (co >= W_KAFELEK && co < W_KAFELEK + n) {
        wybrana = nr[co - W_KAFELEK];
    } else if (co == W_ZAINSTALUJ) {
        pytanie = pytanie_instaluj();
        if (!pytanie)
            zainstaluj();
    } else if (co == W_OTWORZ) {
        c1_log(TAG, "otwórz aplikację %d", wybrana);
        do_nadzorcy(wybrana, 0, 0);
    } else if (co == W_USUN) {
        pytanie = pytanie_usun();
    } else {
        return;
    }
    c1_apl_odswiez(&apl);
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int pod = rodzaj == C1_WSK_WYJSCIE ? -1 : widok_pod(x, y);
    if (rodzaj == C1_WSK_PUSZCZENIE && przycisk == C1_PRZYCISK_LEWY)
        klik(pod);
    if (pod != najechany) {
        najechany = pod;
        c1_apl_odswiez(&apl);
    }
}

static void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    (void)dx;
    if (widok_przewin(x, y, dy)) {
        najechany = widok_pod(x, y);
        c1_apl_odswiez(&apl);
    }
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    (void)mody;
    if (wartosc != 0 && pytanie && kod == KEY_ESC) {
        pytanie = PYT_BRAK;
        c1_apl_odswiez(&apl);
    }
}

static void rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    widok_rysuj(o, m);
}

static void zamykanie(void)
{
    pytanie = PYT_BRAK;
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = C1_APL_SKLEP;
    apl.szer = 760;
    apl.wys = 520;
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.przewin = przewin;
    apl.klawisz = klawisz;
    apl.zamykanie = zamykanie;
    apl.kanaly[0].fd = FD_NADZORCA;
    apl.kanaly[0].dane = odbierz;
    c1_apl_uruchom(&apl);
}
