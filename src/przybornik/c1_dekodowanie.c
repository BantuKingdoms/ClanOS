/* C1 przybornik — a picture through a dekoder (c1_dekodowanie.h). Moved here from Pliki (obrazy.c, 0.8.0 step 4 and
 * 0.8.2 step 3) when Podgląd needed the same (0.8.2 step 4). */
#include "c1_dekodowanie.h"

#include <fcntl.h>
#include <unistd.h>

#include "c1_dekoder.h"
#include "c1_dokument.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "c1_uslugi.h"

enum { E_NIC = 0, E_KANAL, E_TRESC, E_WYNIK }; /* waiting for: the channel to dekoder, a piece, its answer */

const struct c1_dek_praca *c1_dek_robi(const struct c1_dekodowanie *d)
{
    return d->etap != E_NIC ? &d->robi : NULL;
}

const struct c1_dek_praca *c1_dek_czeka(const struct c1_dekodowanie *d)
{
    return d->chce.id != 0 ? &d->chce : NULL;
}

static void zacznij(struct c1_dekodowanie *d)
{
    struct c1_komunikat m = c1_komunikat_nowy(C1_KOM_DEKODER, 0, 0, 0, 0, 0, 0);
    if (d->etap != E_NIC || d->chce.id == 0 || d->czytany_id != 0) /* a piece of the last one still to come: after it */
        return;
    d->robi = d->chce;
    d->chce.id = 0;
    if (d->aktualna != NULL && !d->aktualna(&d->robi))
        return;
    d->etap = E_KANAL;
    if (c1_kanal_wyslij(d->nadzorca, &m, sizeof m, -1) != 0)
        d->etap = E_NIC;
}

void c1_dek_zadaj(struct c1_dekodowanie *d, const struct c1_dek_praca *p)
{
    d->chce = *p;
    zacznij(d);
}

static void skoncz(struct c1_dekodowanie *d)
{
    if (d->fd >= 0)
        close(d->fd);
    d->fd = -1;
    d->apl->kanaly[d->kanal].fd = -1;
    d->etap = E_NIC;
    zacznij(d);
}

static void czytaj_kawalek(struct c1_dekodowanie *d)
{
    struct c1_komunikat m = c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, d->robi.id, (int32_t)C1_DOK_KAWALEK,
                                              (int32_t)d->kawalek, 0, 0, 0);
    d->czytany_id = d->robi.id;
    d->czytany_kawalek = d->kawalek;
    if (d->zrodlo != NULL)
        c1_zrodlo_wyslij(d->zrodlo, C1_KOM_DOK_CZYTAJ, d->robi.id, (int32_t)C1_DOK_KAWALEK, (int32_t)d->kawalek);
    else if (d->skarbiec >= 0)
        c1_kanal_wyslij(d->skarbiec, &m, sizeof m, -1);
}

void c1_dek_kanal(struct c1_dekodowanie *d, int fd)
{
    struct c1_komunikat m = c1_komunikat_nowy(C1_KOM_DEK_OBRAZ, d->robi.id, (int32_t)d->robi.dlugosc, d->robi.mw,
                                              d->robi.mh, 0, 0);
    struct c1_komunikat c = c1_komunikat_nowy(C1_KOM_DEK_CZESC, d->robi.id, d->robi.cx, d->robi.cy, d->robi.cw, d->robi.ch, 0);
    if (d->etap != E_KANAL || fcntl(fd, F_SETFL, O_NONBLOCK) != 0) {
        close(fd);
        return;
    }
    d->fd = fd;
    d->apl->kanaly[d->kanal].fd = fd;
    if (c1_kanal_wyslij(fd, &m, sizeof m, -1) != 0 || (d->robi.cw > 0 && c1_kanal_wyslij(fd, &c, sizeof c, -1) != 0)) {
        c1_log(d->apl->tag, "obraz: wysłanie do dekodera nieudane");
        skoncz(d);
        return;
    }
    d->etap = E_TRESC;
    d->kawalek = 0;
    czytaj_kawalek(d);
}

int c1_dek_tresc(struct c1_dekodowanie *d, const struct c1_komunikat *k, int fd)
{
    struct c1_komunikat m;
    uint64_t od = (uint64_t)d->kawalek * C1_DOK_KAWALEK, dl = d->robi.dlugosc;
    uint64_t ile = dl - od < C1_DOK_KAWALEK ? dl - od : C1_DOK_KAWALEK;
    if (d->czytany_id == 0 || k->obiekt != d->czytany_id || (uint32_t)k->b != d->czytany_kawalek)
        return 0;
    d->czytany_id = 0;
    if (d->etap != E_TRESC || k->obiekt != d->robi.id) { /* the picture is no longer wanted: the next one may start */
        zacznij(d);
        return 1;
    }
    m = c1_komunikat_nowy(C1_KOM_DEK_KAWALEK, d->robi.id, (int32_t)d->kawalek, k->a, 0, 0, 0);
    if (fd < 0 || (uint64_t)k->a != ile || c1_kom_u64(k->c, k->d) != dl ||
        c1_kanal_wyslij(d->fd, &m, sizeof m, fd) != 0) { /* the file changed meanwhile, or dekoder is gone */
        skoncz(d);
        return 1;
    }
    d->kawalek++;
    if ((uint64_t)d->kawalek * C1_DOK_KAWALEK < dl)
        czytaj_kawalek(d);
    else
        d->etap = E_WYNIK;
    return 1;
}

int c1_dek_wynik_skarbca(struct c1_dekodowanie *d, const struct c1_komunikat *k)
{
    if (k->a != C1_KOM_DOK_CZYTAJ || d->czytany_id == 0 || k->obiekt != d->czytany_id)
        return 0;
    d->czytany_id = 0;
    c1_log(d->apl->tag, "obraz: skarbiec nie dał kawałka %u (%d)", d->kawalek, k->b);
    if (d->etap == E_TRESC && k->obiekt == d->robi.id)
        skoncz(d); /* dekoder ends without the rest; it says so (DEK_BLAD) or just ends */
    else
        zacznij(d);
    return 1;
}

void c1_dek_odbierz(struct c1_dekodowanie *d)
{
    struct c1_komunikat k;
    struct c1_dek_wynik w = { C1_DEK_BLAD_USZKODZONY, 0, 0, 0, 0, 0 }; /* it ended without an answer (its time ran out) */
    int fd = -1;
    enum c1_odbior_wynik r = c1_odbierz_komunikat(d->fd, C1_UID_DEKODER, C1_KIER_OD_DEKODERA, &k, &fd);
    if (r == C1_ODB_PUSTO)
        return;
    if (r == C1_ODB_JEST && k.obiekt == d->robi.id && k.typ == C1_KOM_DEK_PIKSELE && d->etap == E_WYNIK)
        w = (struct c1_dek_wynik){ 0, 0, k.a, k.b, k.c, k.d };
    else if (r == C1_ODB_JEST && k.obiekt == d->robi.id && k.typ == C1_KOM_DEK_BLAD)
        w = (struct c1_dek_wynik){ k.a, k.b, 0, 0, 0, 0 };
    if (w.blad != 0 && fd >= 0) {
        close(fd);
        fd = -1;
    }
    d->gotowe(&d->robi, &w, fd);
    if (fd >= 0)
        close(fd);
    skoncz(d); /* one answer per dekoder */
    c1_apl_odswiez(d->apl);
}
