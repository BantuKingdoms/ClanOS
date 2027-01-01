/* C1 przybornik — the source of the files a window shows: skarbiec or a USB stick (c1_zrodlo.h). */
#include "c1_zrodlo.h"

#include <fcntl.h>
#include <unistd.h>

#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_odbior.h"
#include "c1_uslugi.h"

static uint8_t lista[C1_DOK_LISTA_MAKS];

int c1_zrodlo_start(struct c1_zrodlo *z, int fd_skarbca)
{
    z->skarbiec = z->pendrive = -1;
    z->apl->kanaly[z->kanal_skarbca].fd = z->apl->kanaly[z->kanal_pendrive].fd = -1;
    if (fcntl(fd_skarbca, F_GETFD) < 0)
        return -1;
    z->skarbiec = z->apl->kanaly[z->kanal_skarbca].fd = fd_skarbca;
    return 0;
}

void c1_zrodlo_wyslij(struct c1_zrodlo *z, int typ, uint32_t obiekt, int32_t a, int32_t b)
{
    struct c1_komunikat m = c1_komunikat_nowy((enum c1_komunikat_typ)typ, obiekt, a, b, 0, 0, 0);
    int fd = z->na_pendrivie && typ != C1_KOM_DOK_WYBIERZ ? z->pendrive : z->skarbiec;
    if (typ == C1_KOM_DOK_CZYTAJ)
        z->czytany = obiekt, z->czytany_kawalek = (uint32_t)b;
    if (fd >= 0)
        c1_kanal_wyslij(fd, &m, sizeof m, -1);
}

void c1_zrodlo_spis(struct c1_zrodlo *z)
{
    if (z->czeka) {
        z->znowu = 1;
        return;
    }
    z->czeka = 1;
    c1_zrodlo_wyslij(z, C1_KOM_DOK_SPIS, 0, 0, 0);
}

static void zamknij_pendrive(struct c1_zrodlo *z)
{
    if (z->pendrive >= 0)
        close(z->pendrive);
    z->pendrive = z->apl->kanaly[z->kanal_pendrive].fd = -1;
}

/* Another source. A piece asked of the old one will not come: the window hears that it was refused. */
static void przelacz(struct c1_zrodlo *z, int na_pendrivie)
{
    struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_DOK_WYNIK, z->czytany, C1_KOM_DOK_CZYTAJ, C1_DOK_BLAD_BRAK, 0, 0, 0);
    int przerwany = z->czytany != 0;
    z->na_pendrivie = na_pendrivie;
    z->czeka = z->znowu = 0;
    z->czytany = 0;
    z->zmiana(na_pendrivie);
    if (przerwany)
        z->jeden(&k, -1);
}

void c1_zrodlo_do_skarbca(struct c1_zrodlo *z)
{
    if (!z->na_pendrivie)
        return;
    zamknij_pendrive(z);
    przelacz(z, 0);
}

uint32_t c1_zrodlo_plik(struct c1_zrodlo *z, const struct c1_komunikat *k, int fd)
{
    if (k->typ == C1_KOM_PLIK_OTWORZ) {
        c1_log(z->apl->tag, "plik do otwarcia od nadzorcy");
        c1_zrodlo_do_skarbca(z);
        return k->obiekt;
    }
    if (k->typ != C1_KOM_PLIK_PENDRIVE || fd < 0 || fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
        if (fd >= 0)
            close(fd);
        return 0;
    }
    c1_log(z->apl->tag, "plik do otwarcia z pendrive'a");
    zamknij_pendrive(z);
    z->otwarc++;
    z->pendrive = z->apl->kanaly[z->kanal_pendrive].fd = fd;
    przelacz(z, 1);
    return k->obiekt;
}

int c1_zrodlo_lista(struct c1_zrodlo *z, const struct c1_komunikat *k, int fd, struct c1_dok_wpis *w, int maks)
{
    uint32_t kosz;
    int n;
    if (c1_memfd_czytaj(fd, lista, (size_t)k->a) != 0 || (n = c1_dok_lista_czytaj(lista, (size_t)k->a, w, maks, &kosz)) < 0) {
        c1_log(z->apl->tag, "odrzucono listę plików");
        return -1;
    }
    for (int i = 0; i < n && z->na_pendrivie; i++)
        w[i].generacja = UINT32_MAX - z->otwarc; /* never the picture of a file of skarbiec with the same number */
    return n;
}

/* One message of a source; 0 when there are no more. */
static int odbierz(struct c1_zrodlo *z, int pendrive)
{
    struct c1_komunikat k;
    int fd = -1, *kanal = pendrive ? &z->pendrive : &z->skarbiec, uzywany;
    enum c1_odbior_wynik w = c1_odbierz_komunikat(*kanal, pendrive ? C1_UID_CZYTNIK : C1_UID_SKARBIEC, C1_KIER_OD_SKARBCA, &k, &fd);
    if (w == C1_ODB_PUSTO)
        return 0;
    if (w == C1_ODB_KONIEC && pendrive) { /* pulled out: nothing of it can be read any more */
        c1_log(z->apl->tag, "pendrive odłączony");
        zamknij_pendrive(z);
        przelacz(z, 0);
        return 0;
    }
    if (w == C1_ODB_KONIEC) {
        c1_log(z->apl->tag, "skarbiec zamknął kanał");
        z->skarbiec = z->apl->kanaly[z->kanal_skarbca].fd = -1;
        return 0;
    }
    /* the file picker is skarbiec's in both cases */
    uzywany = w == C1_ODB_JEST && (pendrive == z->na_pendrivie || k.typ == C1_KOM_DOK_WYBRANY ||
                                   (k.typ == C1_KOM_DOK_WYNIK && k.a == C1_KOM_DOK_WYBIERZ));
    if (uzywany && k.typ == C1_KOM_DOK_WYBRANY && k.obiekt != 0)
        c1_zrodlo_do_skarbca(z); /* the file picked is there */
    if (uzywany && (k.typ == C1_KOM_DOK_TRESC || (k.typ == C1_KOM_DOK_WYNIK && k.a == C1_KOM_DOK_CZYTAJ))) {
        /* a piece asked for before the source changed there and back is not the one wanted now */
        uzywany = k.obiekt == z->czytany && (k.typ != C1_KOM_DOK_TRESC || (uint32_t)k.b == z->czytany_kawalek);
        z->czytany = uzywany ? 0 : z->czytany;
    }
    if (uzywany)
        z->jeden(&k, fd);
    if (uzywany && z->czeka && (k.typ == C1_KOM_DOK_LISTA || (k.typ == C1_KOM_DOK_WYNIK && k.a == C1_KOM_DOK_SPIS))) {
        z->czeka = 0;
        if (z->znowu) {
            z->znowu = 0;
            c1_zrodlo_spis(z);
        }
    }
    if (fd >= 0)
        close(fd);
    return 1;
}

void c1_zrodlo_odbierz(struct c1_zrodlo *z)
{
    for (int n = 0; n < 32 && z->skarbiec >= 0 && odbierz(z, 0); n++)
        ;
    for (int n = 0; n < 32 && z->pendrive >= 0 && odbierz(z, 1); n++)
        ;
    c1_apl_odswiez(z->apl);
}
