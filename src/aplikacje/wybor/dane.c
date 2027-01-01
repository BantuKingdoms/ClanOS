/* C1 Wybór pliku — skarbiec (fd 4): the request (who asks, for which type), the names of the files (never their
 * content — the table of rights in skarbiec), the choice of the user. Everything skarbiec sends is checked
 * (c1_odbierz_komunikat, c1_dok_lista_czytaj); names never reach the log. Part of Wybór pliku (wybor.h). */
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "c1_jezyk.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_odbior.h"
#include "c1_uslugi.h"
#include "wybor.h"

struct c1_dok_wpis wpisy[C1_DOK_MAKS];
int n_wpisow, gotowe;
struct prosba prosba;
static int skarb = -1, czeka; /* czeka: our answer was sent, the result not here yet */
static uint8_t lista[C1_DOK_LISTA_MAKS];

static void do_skarbca(int typ, uint32_t obiekt)
{
    struct c1_komunikat m = c1_komunikat_nowy((enum c1_komunikat_typ)typ, obiekt, 0, 0, 0, 0, 0);
    if (skarb >= 0)
        c1_kanal_wyslij(skarb, &m, sizeof m, -1);
}

int dane_start(void)
{
    if (fcntl(FD_SKARBIEC, F_GETFD) < 0) {
        c1_log(TAG, "brak kanału do skarbca — nie ma z czego wybierać");
        return -1;
    }
    skarb = FD_SKARBIEC;
    do_skarbca(C1_KOM_DOK_SPIS, 0);
    return skarb;
}

const struct c1_dok_wpis *wpis(uint32_t id)
{
    for (int i = 0; i < n_wpisow; i++)
        if (wpisy[i].id == id)
            return &wpisy[i];
    return NULL;
}

void odpowiedz(uint32_t id)
{
    if (!prosba.jest || skarb < 0)
        exit(0); /* nobody waits for an answer */
    czeka = 1;
    c1_log(TAG, "%s", id != 0 ? "wybrano plik" : "anulowano");
    do_skarbca(C1_KOM_DOK_WYBRANO, id);
}

void miejsce(uint32_t folder, const char *nazwa, size_t dl, int zastap)
{
    struct c1_komunikat m = c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, folder, (int32_t)dl, zastap, 0, 0, 0);
    int fd;
    if (!prosba.jest || skarb < 0 || (fd = c1_memfd_z_danymi("c1-nazwa", nazwa, dl)) < 0)
        return;
    czeka = 1;
    c1_log(TAG, "wybrano miejsce%s", zastap ? " (zastąp)" : "");
    c1_kanal_wyslij(skarb, &m, sizeof m, fd);
    close(fd);
}

static void lista_przyszla(const struct c1_komunikat *k, int fd)
{
    static struct c1_dok_wpis nowe[C1_DOK_MAKS];
    uint32_t kosz;
    int n;
    if (fd < 0 || c1_memfd_czytaj(fd, lista, (size_t)k->a) != 0 ||
        (n = c1_dok_lista_czytaj(lista, (size_t)k->a, nowe, C1_DOK_MAKS, &kosz)) < 0) {
        c1_log(TAG, "odrzucono listę plików ze skarbca");
        return;
    }
    memcpy(wpisy, nowe, (size_t)n * sizeof nowe[0]);
    n_wpisow = n;
    if (!gotowe)
        c1_log(TAG, "pliki wczytane: %d", n_wpisow);
    gotowe = 1;
    po_liscie();
}

static void wynik(const struct c1_komunikat *k)
{
    if (k->a != C1_KOM_DOK_WYBRANO || !czeka)
        return;
    czeka = 0;
    if (k->b == 0)
        exit(0); /* skarbiec gave the file to the application (or took "Anuluj"): the window's work is done */
    zapis_pytaj(k->b == C1_DOK_BLAD_ZAJETA); /* made there meanwhile */
    if (k->b == C1_DOK_BLAD_ZAJETA)
        return;
    blad = prosba.zapis ? T("Tu nie można zapisać. Wybierz inny folder albo nazwę.") : k->b == C1_DOK_BLAD_OTWARTE ? T("Ta aplikacja ma już otwartych 64 plików. Zamknij ją i otwórz ponownie.")
                                       : T("Tego pliku nie można wybrać.");
    c1_log(TAG, "skarbiec odmówił (wynik %d)", k->b);
}

static void prosba_przyszla(const struct c1_komunikat *k, int fd)
{
    char nazwa[C1_DOK_NAZWA] = { 0 };
    if (k->a == 0 && k->d == 0) { /* 0.28.8: who asked is gone — no choice would reach anyone */
        c1_log(TAG, "nikt już nie czeka na plik — zamykam okno");
        exit(0);
    }
    if (k->e > 0 && (fd < 0 || c1_memfd_czytaj(fd, nazwa, (size_t)k->e) != 0 || !c1_dok_nazwa_poprawna(nazwa, (size_t)k->e))) {
        c1_log(TAG, "odrzucono prośbę ze skarbca (nazwa)");
        return;
    }
    prosba.jest = 1;
    prosba.apl = k->a;
    prosba.typ = k->b;
    prosba.rodzina = k->c;
    prosba.strefa = k->d;
    prosba.zapis = k->e > 0;
    c1_log(TAG, "prośba: aplikacja %d, typ %d, rodzina %d%s", k->a, k->b, k->c, prosba.zapis ? ", zapis" : "");
    if (prosba.zapis)
        zapis_nazwa(nazwa);
    po_prosbie();
}

void dane_odbierz(void)
{
    for (int n = 0; n < 32; n++) {
        struct c1_komunikat k;
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(skarb, C1_UID_SKARBIEC, C1_KIER_OD_SKARBCA, &k, &fd);
        if (w == C1_ODB_PUSTO)
            break;
        if (w == C1_ODB_KONIEC) {
            c1_log(TAG, "skarbiec zamknął kanał");
            skarb = -1;
            apl.kanaly[0].fd = -1;
            break;
        }
        if (w != C1_ODB_JEST)
            continue;
        if (k.typ == C1_KOM_DOK_LISTA)
            lista_przyszla(&k, fd);
        else if (k.typ == C1_KOM_DOK_ZMIANA)
            do_skarbca(C1_KOM_DOK_SPIS, 0);
        else if (k.typ == C1_KOM_DOK_PROSBA)
            prosba_przyszla(&k, fd);
        else if (k.typ == C1_KOM_DOK_WYNIK)
            wynik(&k);
        if (fd >= 0)
            close(fd);
    }
    c1_apl_odswiez(&apl);
}
