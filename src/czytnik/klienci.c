/* C1 czytnik — a file opened where it is, without an import (0.30.0, ADR 0116): the application the user opened it in (or
 * nadzorca, for a program in a zone) asks as it asks skarbiec — DOK_SPIS, DOK_CZYTAJ — and gets DOK_LISTA, DOK_TRESC; a file
 * on the stick is read only, so everything else is refused (DOK_WYNIK, C1_DOK_BLAD_PRAWA). An application sees the file it
 * was given and, when it goes through pictures or music, the others of that family in the same folder. Part of czytnik
 * (czytnik.h). */
#include <string.h>
#include <unistd.h>

#include "czytnik.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_uslugi.h"

#define KORZEN_JAKO 1 /* the main folder of a stick has no number of its own; an entry must be in a folder */

static void wyslij(const struct klient *kl, struct c1_komunikat k, int fd)
{
    if (c1_kanal_wyslij(kl->fd, &k, sizeof k, fd) != 0)
        c1_log(TAG, "wysłanie do aplikacji %d nieudane", kl->apl);
}

static void wynik(const struct klient *kl, const struct c1_komunikat *k, int r)
{
    wyslij(kl, c1_komunikat_nowy(C1_KOM_DOK_WYNIK, k->obiekt, k->typ, r, 0, 0, 0), -1);
}

/* 1 when the client may read file `z` (number `id`). */
static int widzi(const struct klient *kl, uint32_t id, const struct znany *z)
{
    const struct znany *dany = kl->plik != 0 ? znany(kl->plik) : NULL;
    int rodzina = dany != NULL ? c1_typ_rodzina(dany->typ) : 0;
    if (z == NULL || z->folder || z->plik.rozmiar > C1_DOK_MAKS_BAJTY)
        return 0;
    if (kl->apl == 0 || id == kl->plik)
        return 1;
    return dany != NULL && (rodzina == C1_RODZINA_OBRAZY || rodzina == C1_RODZINA_MUZYKA) &&
           z->folder_id == dany->folder_id && c1_typ_rodzina(z->typ) == rodzina;
}

struct lista_klienta {
    const struct klient *kl;
    int n;
};
static uint8_t lista[C1_DOK_LISTA_MAKS];

static void do_listy(void *ctx, uint32_t id, const struct znany *z)
{
    struct lista_klienta *l = ctx;
    struct c1_dok_wpis w = { .id = id, .rodzic = z->folder_id != 0 ? z->folder_id : KORZEN_JAKO, .rodzaj = C1_DOK_PLIK,
                             .typ = z->typ, .pochodzenie = C1_POCH_PENDRIVE, .tworca = C1_PROFIL_PLIKI,
                             .rozmiar = z->plik.rozmiar, .utworzono = z->czas, .zmieniono = z->czas };
    if (l->n == C1_DOK_MAKS || !widzi(l->kl, id, z))
        return;
    memcpy(w.nazwa, z->nazwa, sizeof w.nazwa);
    c1_dok_wpis_zapisz(&w, lista + C1_DOK_LISTA_NAGL + (size_t)l->n * C1_DOK_WPIS_BAJTY);
    l->n++;
}

static void wyslij_liste(const struct klient *kl, const struct c1_komunikat *k)
{
    const struct znany *dany = znany(kl->plik);
    struct lista_klienta l = { kl, 0 };
    size_t dl;
    int fd;
    if (dany == NULL) {
        wynik(kl, k, C1_DOK_BLAD_BRAK);
        return;
    }
    znane_folderu(dany->folder_id, do_listy, &l);
    c1_dok_lista_naglowek(l.n, 0, lista);
    dl = C1_DOK_LISTA_NAGL + (size_t)l.n * C1_DOK_WPIS_BAJTY;
    if ((fd = c1_memfd_z_danymi("c1-lista", lista, dl)) < 0) {
        wynik(kl, k, C1_SKARB_PELNY);
        return;
    }
    wyslij(kl, c1_komunikat_nowy(C1_KOM_DOK_LISTA, 0, (int32_t)dl, l.n, 0, 0, 0), fd);
    close(fd);
}

static void wyslij_tresc(const struct klient *kl, const struct c1_komunikat *k)
{
    const struct znany *z = znany(k->obiekt);
    uint64_t od = (uint64_t)k->b * C1_DOK_KAWALEK, zostalo;
    uint32_t ile;
    int fd;
    if (!widzi(kl, k->obiekt, z) || od > z->plik.rozmiar) {
        wynik(kl, k, C1_DOK_BLAD_BRAK);
        return;
    }
    zostalo = z->plik.rozmiar - od;
    ile = zostalo < (uint64_t)k->a ? (uint32_t)zostalo : (uint32_t)k->a;
    if ((fd = tresc_do_memfd(z, NULL, 0, od, ile)) < 0) {
        wynik(kl, k, C1_SKARB_IO);
        return;
    }
    wyslij(kl, c1_komunikat_nowy(C1_KOM_DOK_TRESC, k->obiekt, (int32_t)ile, k->b, c1_kom_niskie(z->plik.rozmiar),
                                 c1_kom_wysokie(z->plik.rozmiar), 0), fd);
    close(fd);
}

void klient_obsluz(const struct klient *kl, const struct c1_komunikat *k)
{
    if (k->typ == C1_KOM_DOK_CZYTAJ)
        wyslij_tresc(kl, k);
    else if (k->typ == C1_KOM_DOK_SPIS && kl->plik != 0)
        wyslij_liste(kl, k);
    else if (c1_kom_dok_prosba(k->typ))
        wynik(kl, k, C1_DOK_BLAD_PRAWA);
}
