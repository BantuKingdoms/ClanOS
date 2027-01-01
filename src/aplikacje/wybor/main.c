/* C1 Wybór pliku — the file picker (0.8.0 step 2, ADR 0030): an application asks skarbiec for a file, nadzorca
 * starts this window, the user picks one file (or "Anuluj") and only that file goes to the application — it never
 * sees the list. 0.28.5: a program in a zone asks the same way, also for a place to save a file (zapis.c). A window of
 * C1 itself: never in the Start menu, never on the bar for good.
 *   top     "<application> prosi o plik …" (who asks comes from skarbiec, not from the application)
 *   left    the standard folders; right: "up", the path, the list (folders first, then files by name; files of
 *           another type than asked for are greyed out)
 *   bottom  Anuluj · Otwórz (also: a double click on a file, Enter; Esc cancels, Backspace goes up)
 * Sandbox: UID 207, seccomp (base + memfd_create, ftruncate), Landlock without any path; skarbiec lets it see the
 * names of the visible files, never their content. Modules: wybor.h. Documentation: docs/komponenty/aplikacje.md. */
#include <stdio.h>
#include <string.h>

#include <linux/input-event-codes.h>

#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_sciezka.h"
#include "c1_teraz.h"
#include "c1_uslugi.h"
#include "c1_zaznaczenie.h"
#include "wybor.h"

#define DWUKLIK 0.45

struct c1_apl apl;
const char *blad;
static uint32_t folder = C1_FOLDER_DOKUMENTY, zaznaczony;
static int widok[C1_DOK_MAKS], n_widok, od, nad_miejscem = -1, nad_wierszem = -1, nad_przyciskiem = -1, nad_w_gore;
static struct {
    uint32_t id;
    double t;
} klik;

/* ---- what the folder shows ---- */

static int pasuje(const struct c1_dok_wpis *w)
{
    if (prosba.zapis)
        return 1; /* a click on a file takes its name */
    return w->rodzaj == C1_DOK_FOLDER || (prosba.typ == 0 && prosba.rodzina == 0) || w->typ == prosba.typ ||
           (prosba.rodzina != 0 && c1_typ_rodzina(w->typ) == prosba.rodzina);
}

static int wierszy_widac(void)
{
    return (apl.wys - STOPKA - WIERSZE_Y) / WIERSZ;
}

static void uloz(void)
{
    n_widok = 0;
    for (int i = 0; i < n_wpisow; i++)
        if (wpisy[i].rodzic == folder && wpisy[i].kosz == 0) {
            int j;
            for (j = n_widok; j > 0 && c1_dok_przed(&wpisy[i], &wpisy[widok[j - 1]]); j--)
                widok[j] = widok[j - 1];
            widok[j] = i;
            n_widok++;
        }
    if (od > n_widok - wierszy_widac())
        od = n_widok - wierszy_widac();
    if (od < 0)
        od = 0;
}

static void loguj_widok(void)
{
    int pasujace = 0;
    for (int i = 0; i < n_widok; i++)
        pasujace += wpisy[widok[i]].rodzaj == C1_DOK_PLIK && pasuje(&wpisy[widok[i]]);
    c1_log(TAG, "widok: %s, %d elementów (plików do wyboru: %d)",
           folder <= C1_FOLDERY_MAKS ? c1_folder_nazwa(folder) : "folder", n_widok, pasujace);
}

static void przejdz(uint32_t f)
{
    folder = f;
    zapis_pytaj(0);
    zaznaczony = 0;
    od = 0;
    klik.id = 0;
    blad = NULL;
    uloz();
    loguj_widok();
}

void po_liscie(void)
{
    if (folder > C1_FOLDERY_MAKS && (wpis(folder) == NULL || wpis(folder)->kosz != 0))
        folder = C1_FOLDER_DOKUMENTY; /* the folder shown went away */
    if (zaznaczony != 0 && wpis(zaznaczony) == NULL)
        zaznaczony = 0;
    uloz();
    loguj_widok();
}

void po_prosbie(void)
{
    if (prosba.zapis)
        przejdz(zapis_folder());
    else
        po_liscie();
    c1_apl_odswiez(&apl);
}

static uint32_t rodzic_tu(void)
{
    const struct c1_dok_wpis *w = folder <= C1_FOLDERY_MAKS ? NULL : wpis(folder);
    return w != NULL ? w->rodzic : 0;
}

static int mozna_otworzyc(void) /* the main button works */
{
    const struct c1_dok_wpis *w = wpis(zaznaczony);
    if (prosba.zapis)
        return zapis_mozna();
    return prosba.jest && w != NULL && w->rodzaj == C1_DOK_PLIK && pasuje(w);
}

/* ---- drawing ---- */

static const char *kto_prosi(void)
{
    if (prosba.strefa)
        return c1_t(c1_strefa(prosba.strefa)->tytul);
    return c1_t(c1_profil_nazwa(c1_apl_profil(prosba.apl)));
}

static void naglowek(struct c1_obraz *o, const struct c1_motyw *m)
{
    char buf[200];
    const char *typ = prosba.typ       ? c1_t(c1_typ_nazwa(prosba.typ))
                      : prosba.rodzina ? c1_t(c1_rodzina_nazwa(prosba.rodzina))
                                       : NULL;
    if (!prosba.jest)
        snprintf(buf, sizeof buf, T("Żadna aplikacja nie prosi teraz o plik."));
    else if (prosba.zapis)
        snprintf(buf, sizeof buf, T("Zapisz z %s w Plikach"), kto_prosi());
    else if (typ != NULL)
        snprintf(buf, sizeof buf, T("%s prosi o plik (%s). Dostanie tylko ten, który wybierzesz."), kto_prosi(), typ);
    else
        snprintf(buf, sizeof buf, T("%s prosi o plik. Dostanie tylko ten, który wybierzesz."), kto_prosi());
    c1_tekst(o, C1_CZ_TEKST_MOCNA, 18, PROSBA_Y, buf, c1_kolor(m->tekst, 255), apl.szer - 36);
}

static void miejsca(struct c1_obraz *o, const struct c1_motyw *m)
{
#define X_MIEJSCE(n, nr, nazwa, ik) { nazwa, C1_IK_##ik },
    static const struct {
        const char *nazwa;
        enum c1_ikona ik;
    } t[] = { C1_FOLDERY(X_MIEJSCE) };
#undef X_MIEJSCE
    uint32_t korzen = folder;
    while (korzen > C1_FOLDERY_MAKS && wpis(korzen) != NULL)
        korzen = wpis(korzen)->rodzic;
    for (int i = 0; i < C1_FOLDERY_MAKS; i++) {
        int32_t y = NAV_Y + i * NAV_WIERSZ;
        int wybrane = korzen == (uint32_t)i + 1;
        if (wybrane || i == nad_miejscem)
            c1_zaokraglony(o, 8, (float)y, BOK - 16, NAV_WIERSZ - 4, 8, c1_kolor(wybrane ? m->zaznaczenie : m->najechanie, 255));
        c1_ikona(o, t[i].ik, 18, (float)y + 6, 18, c1_kolor(wybrane ? m->tekst : m->tekst2, 255));
        c1_tekst(o, wybrane ? C1_CZ_TEKST_MOCNA : C1_CZ_TEKST, 46, y + 20, c1_t(t[i].nazwa),
                 c1_kolor(wybrane ? m->tekst : m->tekst2, 255), 0);
    }
    c1_prostokat(o, BOK, NAV_Y - 4, 1, apl.wys - NAV_Y - (prosba.zapis ? STOPKA + 8 : 12),
                 c1_kolor(m->tekst, 20)); /* "Zapisz jako": only to the footer */
}

static void sciezka(struct c1_obraz *o, const struct c1_motyw *m)
{
    const char *nazwy[C1_DOK_GLEBOKOSC + 2];
    char buf[C1_SCIEZKA_BAJTY];
    int n = 0;
    uint32_t f = folder;
    while (f != 0 && n < C1_DOK_GLEBOKOSC + 2) {
        const struct c1_dok_wpis *w = f <= C1_FOLDERY_MAKS ? NULL : wpis(f);
        nazwy[n++] = f <= C1_FOLDERY_MAKS ? c1_t(c1_folder_nazwa(f)) : w != NULL ? w->nazwa : "?";
        f = w == NULL ? 0 : w->rodzic;
    }
    c1_sciezka_tekst(nazwy, n, C1_CZ_TEKST_MOCNA, LISTA_W - 44, buf);
    c1_zaokraglony(o, LISTA_X, SCIEZKA_Y, 32, 32, 8, c1_kolor(nad_w_gore && rodzic_tu() ? m->najechanie : m->pole, 255));
    c1_ikona(o, C1_IK_W_GORE, LISTA_X + 6, SCIEZKA_Y + 6, 20, c1_kolor(m->tekst2, rodzic_tu() ? 255 : 70));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, LISTA_X + 44, SCIEZKA_Y + 22, buf, c1_kolor(m->tekst, 255), LISTA_W - 44);
}

static enum c1_ikona ikona(const struct c1_dok_wpis *w)
{
#define X_IKONA(n, nr, opis, ik, ...) case nr: return C1_IK_##ik;
    if (w->rodzaj == C1_DOK_FOLDER)
        return C1_IK_FOLDER;
    switch (w->typ) {
        C1_TYPY(X_IKONA)
    default:
        return C1_IK_PLIK;
    }
#undef X_IKONA
}

static void lista(struct c1_obraz *o, const struct c1_motyw *m)
{
    int w = wierszy_widac();
    if (gotowe && n_widok == 0)
        c1_tekst(o, C1_CZ_TEKST, LISTA_X + 12, WIERSZE_Y + 24, T("Ten folder jest pusty."), c1_kolor(m->tekst3, 255), 0);
    for (int i = od; i < n_widok && i < od + w; i++) {
        const struct c1_dok_wpis *e = &wpisy[widok[i]];
        int32_t y = WIERSZE_Y + (i - od) * WIERSZ;
        uint32_t kolor = c1_kolor(pasuje(e) ? m->tekst : m->tekst3, 255);
        if (e->id == zaznaczony || i == nad_wierszem)
            c1_zaokraglony(o, LISTA_X, (float)y + 1, LISTA_W, WIERSZ - 2, 6,
                           c1_kolor(e->id == zaznaczony ? m->zaznaczenie : m->najechanie, 255));
        c1_ikona(o, ikona(e), LISTA_X + 10, (float)y + 5, 20,
                 e->rodzaj == C1_DOK_FOLDER ? c1_kolor(m->akcent_tekst, 255) : kolor);
        c1_tekst(o, C1_CZ_TEKST, LISTA_X + 40, y + 20, e->nazwa, kolor, LISTA_W - 52);
    }
    if (n_widok > w && !prosba.zapis) { /* more than fits: where we are */
        char buf[48];
        snprintf(buf, sizeof buf, T("%d–%d z %d (strzałki, kółko)"), od + 1, od + w < n_widok ? od + w : n_widok, n_widok);
        c1_tekst(o, C1_CZ_MALA, LISTA_X, apl.wys - STOPKA + 34, buf, c1_kolor(m->tekst3, 255), 0);
    }
}

static int przyciski(struct c1_przycisk *p)
{
    int32_t y = apl.wys - STOPKA + 14, x = apl.szer - 16 - PRZYCISK_W;
    p[0] = (struct c1_przycisk){ x, y, PRZYCISK_W, PRZYCISK_H,
                                 !prosba.zapis ? T("Otwórz") : zapis_pyta() ? T("Zastąp") : T("Zapisz"), C1_PRZ_GLOWNY };
    p[1] = (struct c1_przycisk){ x - 8 - PRZYCISK_W, y, PRZYCISK_W, PRZYCISK_H,
                                 zapis_pyta() ? T("Inna nazwa") : T("Anuluj"), C1_PRZ_ZWYKLY };
    return 2;
}

static void rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    struct c1_przycisk p[2];
    int n = przyciski(p);
    naglowek(o, m);
    miejsca(o, m);
    sciezka(o, m);
    lista(o, m);
    c1_prostokat(o, prosba.zapis ? 16 : LISTA_X, apl.wys - STOPKA, prosba.zapis ? apl.szer - 32 : LISTA_W, 1,
                 c1_kolor(m->tekst, 20));
    if (prosba.zapis)
        zapis_rysuj(o, m, 16, p[1].y, p[1].x - 16 - 12);
    if (blad != NULL)
        c1_tekst(o, C1_CZ_MALA, LISTA_X, apl.wys - STOPKA + (prosba.zapis ? -10 : 34), blad, c1_kolor(m->akcent_tekst, 255),
                 prosba.zapis ? LISTA_W : p[1].x - LISTA_X - 12);
    c1_przycisk(o, m, &p[0], C1_CZ_MALA_MOCNA, nad_przyciskiem == 0 && mozna_otworzyc(), mozna_otworzyc());
    c1_przycisk(o, m, &p[1], C1_CZ_MALA_MOCNA, nad_przyciskiem == 1, 1);
    (void)n;
}

/* ---- the mouse and keys ---- */

static void wybierz_zaznaczony(void)
{
    const struct c1_dok_wpis *w = wpis(zaznaczony);
    if (w != NULL && w->rodzaj == C1_DOK_FOLDER)
        przejdz(w->id);
    else if (prosba.zapis)
        zapis_zapisz(folder, 0); /* a double click on a file: its name is in the field */
    else if (mozna_otworzyc())
        odpowiedz(zaznaczony);
}

/* The main button: "Zapisz", "Zastąp", "Otwórz"; Anuluj — or back to the name. */
static void glowny(void)
{
    if (prosba.zapis)
        zapis_zapisz(folder, zapis_pyta());
    else
        wybierz_zaznaczony();
}

static void anuluj(void)
{
    if (zapis_pyta())
        zapis_pytaj(0);
    else
        odpowiedz(0);
}

static void zaznacz_wiersz(int i)
{
    int w = wierszy_widac();
    if (i < 0 || i >= n_widok)
        return;
    zaznaczony = wpisy[widok[i]].id;
    blad = NULL;
    if (i < od)
        od = i;
    if (i >= od + w)
        od = i - w + 1;
}

static int wiersz_pod(int32_t x, int32_t y)
{
    int r = (y - WIERSZE_Y) / WIERSZ;
    if (x < LISTA_X || x >= LISTA_X + LISTA_W || y < WIERSZE_Y || r >= wierszy_widac() || od + r >= n_widok)
        return -1;
    return od + r;
}

static void klik_w_wiersz(int i)
{
    double t = c1_teraz();
    uint32_t id = wpisy[widok[i]].id;
    if (klik.id == id && t - klik.t < DWUKLIK) {
        klik.id = 0;
        zaznaczony = id;
        wybierz_zaznaczony();
        return;
    }
    klik.id = id;
    klik.t = t;
    zaznacz_wiersz(i);
    if (prosba.zapis && wpisy[widok[i]].rodzaj == C1_DOK_PLIK)
        zapis_nazwa(wpisy[widok[i]].nazwa); /* save over it: "Zastąpić?" asks */
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    struct c1_przycisk p[2];
    int n = przyciski(p), mj = -1, wr = -1, pr = -1, wg = 0;
    if (rodzaj != C1_WSK_WYJSCIE) {
        mj = x >= 8 && x < BOK - 8 && y >= NAV_Y && y < NAV_Y + C1_FOLDERY_MAKS * NAV_WIERSZ ? (y - NAV_Y) / NAV_WIERSZ : -1;
        wr = wiersz_pod(x, y);
        pr = c1_przycisk_pod(p, n, x, y);
        wg = x >= LISTA_X && x < LISTA_X + 32 && y >= SCIEZKA_Y && y < SCIEZKA_Y + 32;
    }
    if (mj != nad_miejscem || wr != nad_wierszem || pr != nad_przyciskiem || wg != nad_w_gore) {
        nad_miejscem = mj;
        nad_wierszem = wr;
        nad_przyciskiem = pr;
        nad_w_gore = wg;
        c1_apl_odswiez(&apl);
    }
    if (rodzaj != C1_WSK_PUSZCZENIE || przycisk != C1_PRZYCISK_LEWY)
        return;
    if (mj >= 0)
        przejdz((uint32_t)mj + 1);
    else if (pr == 0)
        glowny();
    else if (pr == 1)
        anuluj();
    else if (wg && rodzic_tu())
        przejdz(rodzic_tu());
    else if (wr >= 0)
        klik_w_wiersz(wr);
    c1_apl_odswiez(&apl);
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    const struct c1_dok_wpis *w = wpis(zaznaczony);
    int i = -1;
    if (wartosc == 0)
        return;
    for (int j = 0; j < n_widok; j++)
        if (wpisy[widok[j]].id == zaznaczony)
            i = j;
    i = prosba.zapis && (kod == KEY_HOME || kod == KEY_END) ? -1 /* those are the name's */
                                                            : c1_zazn_wiersz_klawisza(kod, i, n_widok, wierszy_widac());
    if (i >= 0)
        zaznacz_wiersz(i);
    else if (kod == KEY_ENTER || kod == KEY_KPENTER)
        prosba.zapis && (w == NULL || w->rodzaj != C1_DOK_FOLDER) ? glowny() : wybierz_zaznaczony();
    else if (kod == KEY_ESC)
        anuluj();
    else if (prosba.zapis && !zapis_pyta() && zapis_klawisz(kod, mody))
        zaznaczony = 0, blad = NULL; /* typing: Enter saves */
    else if (kod == KEY_BACKSPACE && !prosba.zapis && rodzic_tu())
        przejdz(rodzic_tu());
    c1_apl_odswiez(&apl);
}

/* The wheel or two fingers over the list (0.10.0 step 4): its rows. */
static void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    static int32_t reszta;
    int bylo = od;
    (void)dx;
    if (x < LISTA_X || x >= LISTA_X + LISTA_W || y < WIERSZE_Y)
        return;
    od += c1_przewin_wiersze(&reszta, dy);
    if (od > n_widok - wierszy_widac())
        od = n_widok - wierszy_widac();
    if (od < 0)
        od = 0;
    if (od != bylo) {
        nad_wierszem = wiersz_pod(x, y);
        c1_apl_odswiez(&apl);
    }
}

static void wklej(const char *t, size_t n)
{
    if (prosba.zapis && !zapis_pyta())
        zapis_wklej(t, n);
    c1_apl_odswiez(&apl);
}

/* The window's × is "Anuluj": the application hears that the user changed their mind. */
static void zamykanie(void)
{
    if (prosba.jest)
        odpowiedz(0);
}

int main(void)
{
    struct c1_przycisk p[2];
    apl.tag = TAG;
    apl.numer = C1_APL_WYBOR;
    apl.szer = SZER;
    apl.wys = WYS;
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    apl.przewin = przewin;
    apl.zamykanie = zamykanie;
    apl.wklej = wklej;
    apl.kanaly[0].fd = dane_start();
    apl.kanaly[0].dane = dane_odbierz;
    przyciski(p);
    /* the tests click by this line */
    c1_log(TAG, "układ: miejsca od %d,%d co %d; wiersze od %d,%d co %d; Otwórz %d,%d; Anuluj %d,%d", BOK / 2,
           NAV_Y + NAV_WIERSZ / 2, NAV_WIERSZ, LISTA_X + 120, WIERSZE_Y + WIERSZ / 2, WIERSZ, p[0].x + p[0].w / 2,
           p[0].y + p[0].h / 2, p[1].x + p[1].w / 2, p[1].y + p[1].h / 2);
    c1_apl_uruchom(&apl);
}
