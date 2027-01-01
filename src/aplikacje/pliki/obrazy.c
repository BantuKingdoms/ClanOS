/* C1 Pliki — pictures (0.8.0 step 4, ADR 0032; pieces and more formats: 0.8.2 step 3): the thumbnail of a picture file
 * in the details (the types of family "obrazy": PNG, JPEG, GIF, BMP, WebP) and "Ustaw jako tapetę"; of a document of an office
 * program the preview it keeps in itself (0.30.0, ADR 0117) — without one there is its icon, as before.
 *
 * Pliki never decode a picture themselves: a dekoder does, through c1_dekodowanie (przybornik, shared with Podgląd
 * since 0.8.2 step 4): the dekoder from nadzorca on fd 6, the file piece by piece from skarbiec, passed on unread. The
 * thumbnail (at most MIN_W × MIN_H) is copied in here; the wallpaper (at most C1_DEK_MAKS_W × C1_DEK_MAKS_H) goes on
 * to ekran unread (TAPETA_ZDJECIE). Part of Pliki (pliki.h). */
#include <stdio.h>
#include <string.h>

#include "c1_dekodowanie.h"
#include "c1_jezyk.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_uslugi.h"
#include "pliki.h"

enum cel { CEL_MINIATURA = 1, CEL_TAPETA = 2 };

static struct c1_dekodowanie dek;
/* The thumbnail is decoded in screen px (ADR 0089): sharp at 125 and 150 %. */
#define MIN_MAKS_PX ((MIN_W * 3 / 2) * (MIN_H * 3 / 2))
static uint32_t miniatura[MIN_MAKS_PX];
static struct miniatura {
    uint32_t id, gen, w, h;
    int blad, mpx;   /* C1_DEK_BLAD_* when the picture could not be shown (mpx: how large it is) */
    int32_t mw, mh;  /* the box it was asked for: a new scale asks again */
} min;

/* The box of a thumbnail at the scale in force, screen px. */
static int32_t min_w(void)
{
    return c1_na_ekran(MIN_W);
}

static int32_t min_h(void)
{
    return c1_na_ekran(MIN_H);
}
static char tapeta_tekst[96];
const char *tapeta_stan; /* a message for the footer about the wallpaper (NULL: none) */

int obraz_pliku(const struct c1_dok_wpis *w)
{
    return w != NULL && !tu.pendrive && w->rodzaj == C1_DOK_PLIK && w->rozmiar > 0 && w->rozmiar <= C1_DEK_MAKS_BAJTY &&
           c1_typ_rodzina(w->typ) == C1_RODZINA_OBRAZY;
}

/* 0.30.0: a file with something to show in the details — a picture, or a document that may keep a preview. */
static int z_miniatura(const struct c1_dok_wpis *w)
{
    return obraz_pliku(w) || (w != NULL && !tu.pendrive && w->rodzaj == C1_DOK_PLIK && w->rozmiar > 0 &&
                              w->rozmiar <= C1_DEK_MAKS_BAJTY && c1_typ_z_podgladem(w->typ));
}

/* The file is still a picture of ours with the content it had when it was asked for. */
static int aktualna(struct c1_dek_praca *p)
{
    const struct c1_dok_wpis *w = wpis(p->id);
    if (w == NULL || w->generacja != p->gen || !(p->cel == CEL_TAPETA ? obraz_pliku(w) : z_miniatura(w)))
        return 0;
    p->dlugosc = w->rozmiar;
    return 1;
}

static void zadaj(const struct c1_dok_wpis *w, enum cel cel)
{
    struct c1_dek_praca p = { w->id, w->generacja, w->rozmiar, cel == CEL_TAPETA ? C1_DEK_MAKS_W : min_w(),
                              cel == CEL_TAPETA ? C1_DEK_MAKS_H : min_h(), cel, 0, 0, 0, 0 };
    c1_dek_zadaj(&dek, &p);
}

void obraz_miniatura(uint32_t id)
{
    const struct c1_dok_wpis *w = wpis(id);
    const struct c1_dek_praca *robi = c1_dek_robi(&dek), *czeka = c1_dek_czeka(&dek);
    if (!z_miniatura(w) || (min.id == id && min.gen == w->generacja && min.mw == min_w() && min.mh == min_h()) ||
        (robi != NULL && robi->id == id && robi->cel == CEL_MINIATURA))
        return;
    if (czeka == NULL || czeka->cel == CEL_MINIATURA) /* a wallpaper asked for is not dropped for a thumbnail */
        zadaj(w, CEL_MINIATURA);
}

void obraz_tapeta(uint32_t id)
{
    const struct c1_dok_wpis *w = wpis(id);
    if (!obraz_pliku(w))
        return;
    tapeta_stan = T("Przygotowuję tapetę…");
    c1_log(TAG, "tapeta ze zdjęcia: przygotowanie");
    zadaj(w, CEL_TAPETA);
}

void obraz_kanal(int fd)
{
    c1_dek_kanal(&dek, fd);
}

int obraz_tresc(const struct c1_komunikat *k, int fd)
{
    return c1_dek_tresc(&dek, k, fd);
}

int obraz_wynik(const struct c1_komunikat *k)
{
    return c1_dek_wynik_skarbca(&dek, k);
}

static void tapeta(const struct c1_dek_wynik *w, int fd)
{
    struct c1_komunikat m = c1_komunikat_nowy(C1_KOM_TAPETA_ZDJECIE, 0, w->w, w->h, 0, 0, 0);
    if (c1_memfd_sprawdz(fd, (size_t)w->w * (size_t)w->h * 4) != 0 || /* ekran checks it again; a bad one should not even get there */
        c1_kanal_wyslij(apl.k.fd, &m, sizeof m, fd) != 0) {
        tapeta_stan = T("Nie udało się ustawić tapety.");
        return;
    }
    tapeta_stan = T("Tapeta ustawiona.");
    c1_log(TAG, "tapeta ze zdjęcia: %dx%d wysłana do ekranu", w->w, w->h);
}

static void blad_dekodera(const struct c1_dek_praca *p, int kod, int mpx)
{
    if (kod == C1_DEK_BLAD_DUZY)
        c1_log(TAG, "obraz: dekoder nie odczytał pliku (%d): %d Mpx", kod, mpx);
    else
        c1_log(TAG, "obraz: dekoder nie odczytał pliku (%d)", kod);
    if (p->cel == CEL_MINIATURA) {
        min = (struct miniatura){ p->id, p->gen, 0, 0, kod, mpx, p->mw, p->mh };
        return;
    }
    if (kod == C1_DEK_BLAD_DUZY)
        snprintf(tapeta_tekst, sizeof tapeta_tekst, T("Zdjęcie ma %d Mpx. C1 pokazuje do %d Mpx."), mpx, C1_DEK_MAKS_MPX);
    else
        snprintf(tapeta_tekst, sizeof tapeta_tekst, "%s",
                 kod == C1_DEK_BLAD_PAMIEC ? T("Za mało pamięci, żeby pokazać to zdjęcie.") : T("Tego zdjęcia nie da się odczytać."));
    tapeta_stan = tapeta_tekst;
}

/* The answer of dekoder (c1_dekodowanie). */
static void zdekodowane(const struct c1_dek_praca *p, const struct c1_dek_wynik *w, int fd)
{
    if (w->blad != 0) {
        blad_dekodera(p, w->blad, w->mpx);
        return;
    }
    if (p->cel == CEL_TAPETA) {
        tapeta(w, fd);
        return;
    }
    if (w->w > p->mw || w->h > p->mh || (size_t)w->w * (size_t)w->h > MIN_MAKS_PX ||
        c1_memfd_czytaj(fd, miniatura, (size_t)w->w * (size_t)w->h * 4) != 0) {
        c1_log(TAG, "obraz: odrzucono miniaturę od dekodera");
        return;
    }
    min = (struct miniatura){ p->id, p->gen, (uint32_t)w->w, (uint32_t)w->h, 0, 0, p->mw, p->mh };
    c1_log(TAG, "miniatura: %dx%d", w->w, w->h);
}

static void dekoder_odbierz(void)
{
    c1_dek_odbierz(&dek);
}

void obrazy_start(int skarbiec)
{
    dek = (struct c1_dekodowanie){ .apl = &apl, .kanal = KANAL_DEKODER, .nadzorca = FD_PENDRIVE, .skarbiec = skarbiec,
                                   .aktualna = aktualna, .gotowe = zdekodowane, .fd = -1 };
    apl.kanaly[KANAL_DEKODER].fd = -1;
    apl.kanaly[KANAL_DEKODER].dane = dekoder_odbierz;
}

/* ---- in the details ---- */

int32_t obraz_rysuj(struct c1_obraz *o, const struct c1_motyw *m, const struct c1_dok_wpis *w, int32_t x, int32_t y)
{
    const char *t = NULL, *t2 = NULL;
    char ile[48], gran[48];
    int ten = min.id == w->id && min.gen == w->generacja && min.mw == min_w() && min.mh == min_h();
    if (!z_miniatura(w))
        return 0;
    if (!ten && min.id == w->id)
        obraz_miniatura(w->id); /* a new scale: the thumbnail again, in the new size */
    if (!obraz_pliku(w) && (!ten || min.blad != 0)) /* a document without a preview (or none yet): its icon */
        return 0;
    c1_zaokraglony(o, (float)x, (float)y, MIN_W, MIN_H, 8, c1_kolor(m->tekst, 12));
    if (ten && min.blad == 0) /* in screen px, centred in the box */
        c1_naloz_sprite(o, miniatura, min.w, min.h, c1_na_ekran(x) + (min_w() - (int32_t)min.w) / 2,
                        c1_na_ekran(y) + (min_h() - (int32_t)min.h) / 2);
    else if (ten && min.blad == C1_DEK_BLAD_DUZY) {
        snprintf(ile, sizeof ile, T("Zdjęcie ma %d Mpx."), min.mpx);
        t = ile;
        snprintf(gran, sizeof gran, T("C1 pokazuje do %d Mpx"), C1_DEK_MAKS_MPX);
        t2 = gran;
    } else if (ten)
        t = min.blad == C1_DEK_BLAD_PAMIEC ? T("Za mało pamięci na miniaturę") : T("Miniatura niedostępna");
    else
        t = T("Wczytywanie miniatury…");
    if (t != NULL) {
        int32_t ty = y + MIN_H - (t2 != NULL ? 42 : 24);
        c1_ikona(o, C1_IK_OBRAZ, (float)x + MIN_W / 2 - 20, (float)y + 40, 40, c1_kolor(m->tekst3, 255));
        c1_tekst(o, C1_CZ_MALA, x + 16, ty, t, c1_kolor(m->tekst3, 255), MIN_W - 32);
        if (t2 != NULL)
            c1_tekst(o, C1_CZ_MALA, x + 16, ty + 18, t2, c1_kolor(m->tekst3, 255), MIN_W - 32);
    }
    return MIN_H;
}

/* The button under the thumbnail (outside Kosz): 1 and its place in *p when the selected file is a picture. */
int obraz_przycisk(struct c1_przycisk *p)
{
    static int zalogowany;
    if (tu.kosz || zaznaczony == 0 || !obraz_pliku(wpis(zaznaczony)))
        return 0;
    *p = (struct c1_przycisk){ SZCZEGOLY_X + 16, SZCZEGOLY_TAPETA_Y, MIN_W, PRZYCISK_H, T("Ustaw jako tapetę"), C1_PRZ_ZWYKLY };
    if (!zalogowany++) /* the tests click by this line */
        c1_log(TAG, "przycisk tapety: %d,%d", p->x + p->w / 2, p->y + p->h / 2);
    return 1;
}
