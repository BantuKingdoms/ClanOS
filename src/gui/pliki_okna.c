/* C1 gui — the files of a zone's window: the panel of its button "Pliki" (0.28.5, ADR 0104 p. 6; the owner's sketch A).
 * ekran draws the button in the middle of the window's bar and says it was clicked (STREFA_PLIKI_KLIK); this panel opens
 * under it: the files of that window, the ones that are only in its program first ("Zapisz w Plikach" — nadzorca still has
 * them: strefy_pliki.c), then the ones already in Pliki, with when (a click shows the file in Pliki); below — a file from
 * Pliki into the program, picked in "Wybór pliku" (skarbiec: DOK_WYBIERZ for that zone): "Otwórz plik z Plików…", or for a
 * program that opens no type of file (Discord) "Dodaj plik z Plików…" — it lands as if dropped in the middle of the window.
 * What the button says goes to ekran (STREFA_PLIKI_STAN). The names are the zone's, checked by nadzorca and here
 * (pobranie.c), and stay in this memory until the window closes; the log has numbers only. Also "Otwórz w…": the menu of
 * the programs that open a file (wiadomosc.c, pobranie.c). Drawn on the panel of the right-click menu (kontekst.c). */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "gui.h"
#include "c1_czas.h"
#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_przeciaganie.h"
#include "c1_teraz.h"

#define SZER 420
#define PAD 16
#define LISTA_Y 48   /* the first row (above it: the title) */
#define WIERSZ 46
#define WIERSZY 5    /* shown at most */
#define PUSTO 44     /* no file yet: one row of text */
#define DOL 64       /* a hairline and the main button */
#define PONOWNIE_S 0.3
_Static_assert(SZER <= KONT_SZER && LISTA_Y + WIERSZY * WIERSZ + DOL <= KONT_WYS, "panel „Pliki” w panelu kontekst.c");

enum { M_BRAK = -1, M_DODAJ = 100, M_ZAPISZ = 200 }; /* under the pointer: a row 0.., its button (M_ZAPISZ + row), the main one */

static struct okno_plikow {
    int n;
    struct plik_okna p[OKNO_PLIKOW]; /* the newest first */
    int32_t stan;                    /* what ekran was told last (do_zapisania | panel << 8) */
} okna[C1_STREFY_MAKS + 1];
static int strefa, hover = M_BRAK;   /* the panel's zone (the last one when it is closed: never 0 again) */
static int otwarty;                  /* the panel is open, or closed since the last loop */
static int wybierana;                /* the zone the file picker is open for (0: none) */
static double zamkniety;             /* when the panel closed: the click on its button that closed it does not open it again */
static int zamknieta_strefa;

static const struct okienko_wlasne okienko;

/* ---- the files ---- */

static int do_zapisania(int z)
{
    int ile = 0;
    for (int i = 0; i < okna[z].n; i++)
        ile += okna[z].p[i].gdzie == C1_POB_GDZIE_NIGDZIE;
    return ile;
}

static void powiedz(int z, int zapisano)
{
    int ile = do_zapisania(z), panel = kontekst_pokazuje(&okienko) && strefa == z;
    if (!zapisano && okna[z].stan == (ile | panel << 8))
        return;
    okna[z].stan = ile | panel << 8;
    c1_wyslij(&k, c1_komunikat_nowy(C1_KOM_STREFA_PLIKI_STAN, 0, z, ile, zapisano, panel, 0));
}

static void usun(int z, int i)
{
    memmove(&okna[z].p[i], &okna[z].p[i + 1], (size_t)(okna[z].n - i - 1) * sizeof okna[z].p[0]);
    okna[z].n--;
}

static void zmiana_panelu(int z)
{
    if (!kontekst_pokazuje(&okienko) || strefa != z)
        return;
    hover = M_BRAK;
    kontekst.brudna = 1;
}

/* A file of zone z: only in its program, or saved now. The same one (its number there, or in Pliki) is one row. */
void okno_plik(int z, const struct plik_okna *p)
{
    struct okno_plikow *o = &okna[z];
    int ost;
    for (int i = o->n - 1; i >= 0; i--)
        if (o->p[i].nr == p->nr || (p->id != 0 && o->p[i].id == p->id))
            usun(z, i);
    if (o->n == OKNO_PLIKOW) { /* full: the oldest saved one goes, or the oldest */
        for (ost = o->n - 1; ost > 0 && o->p[ost].gdzie == C1_POB_GDZIE_NIGDZIE; ost--)
            ;
        usun(z, ost > 0 ? ost : o->n - 1);
    }
    memmove(&o->p[1], &o->p[0], (size_t)o->n * sizeof o->p[0]);
    o->p[0] = *p;
    o->p[0].czas = (int64_t)time(NULL);
    o->n++;
    powiedz(z, p->gdzie != C1_POB_GDZIE_NIGDZIE);
    zmiana_panelu(z);
}

/* The zone has file nr no more, and it is not in Pliki (its program deleted it, the session ended). */
void okno_plik_zniknal(int z, int32_t nr)
{
    for (int i = okna[z].n - 1; i >= 0; i--)
        if (okna[z].p[i].nr == nr && okna[z].p[i].gdzie == C1_POB_GDZIE_NIGDZIE)
            usun(z, i);
    powiedz(z, 0);
    zmiana_panelu(z);
}

void okno_pliki_koniec(int z)
{
    okna[z].n = 0;
    okna[z].stan = 0; /* ekran forgot it with the window */
    prosba_koniec(z);
    if (kontekst_pokazuje(&okienko) && strefa == z)
        kontekst_zamknij();
}

/* ---- "Otwórz w…": the programs that open a file of type `typ`, in a menu at (x, y) ---- */

enum { A_PROGRAM = 10, A_SESJA = A_PROGRAM + C1_PROGRAM_STREFY + C1_STREFY_MAKS }; /* + the program; + the zone (a copy) */
_Static_assert((int)C1_PO_POMIN < A_PROGRAM, "„Otwórz w…”: the answers of a window (C1_PO_*) are below the programs");
static struct {
    uint32_t id;
    int32_t x, y;
} otwierany;

static void otworz(int akcja)
{
    if (akcja > A_SESJA && akcja <= A_SESJA + C1_STREFY_MAKS)
        plik_id_do_strefy(otwierany.id, akcja - A_SESJA, C1_PS_TRYB_OTWORZ);
    else if (akcja > A_PROGRAM && akcja <= A_SESJA)
        plik_id_otworz(otwierany.id, akcja - A_PROGRAM);
    else if (akcja == C1_PO_OK)
        otworz_pliki(otwierany.id, C1_PLIKI_MIEJSCE);
}

void okno_otworz_w(uint32_t id, int typ, int32_t x, int32_t y)
{
    struct c1_menu m;
    int32_t gx, gy;
    otwierany.id = id;
    c1_menu_za_pomoca(&m, typ, k.ustawienia[C1_UST_OTWIERANIE + typ - 1], sklep_programy(), 0);
    if (m.n == 0) {
        c1_menu_bez_aplikacji(&m, typ, 1);
        m.p[m.n - 1].akcja = C1_PO_OK; /* "Pokaż w Plikach" */
    }
    for (int i = m.n - 1; i >= 0; i--) {
        struct c1_menu_poz *p = &m.p[i];
        if (p->akcja == C1_MA_ZAWSZE) { /* the default is chosen in Ustawienia and in the menu of a file */
            memmove(p, p + 1, (size_t)(m.n - i - 1) * sizeof *p);
            m.n--;
        } else if (p->akcja == C1_MA_APLIKACJA) {
            p->akcja = A_PROGRAM + p->arg;
        } else if (p->akcja == C1_MA_W_SESJI) {
            p->akcja = A_SESJA + p->arg;
        }
    }
    c1_menu_polozenie(&m, x, y, k.szer_ekranu, k.wys_ekranu, &gx, &gy);
    kontekst_okienko(&m, "otwórz w", gx, gy, otworz);
}

/* ---- a file from Pliki into the program ---- */

/* 1: the program opens files itself (a browser, LibreOffice); 0: they are given to it as dropped (Discord). */
static int otwiera_pliki(int z)
{
    if (c1_strefa(z)->zrodlo != C1_OBRAZ_SKLEP)
        return 1;
    for (int t = 1; t <= C1_TYPY_MAKS; t++)
        if (c1_dok_otwiera(C1_PROGRAM_STREFY + z, t))
            return 1;
    return 0;
}

static const char *etykieta_dodaj(int z)
{
    return otwiera_pliki(z) ? T("Otwórz plik z Plików…") : T("Dodaj plik z Plików…");
}

/* DOK_WYBRANY: the user picked file `id` for zone `wybierana` (0: changed their mind). */
void okno_wybrano(uint32_t id)
{
    const struct okno *o = wybierana ? okno_aplikacji(POZYCJA_STREFY(wybierana)) : NULL;
    int z = wybierana;
    wybierana = 0;
    if (z == 0 || id == 0)
        return;
    if (!otwiera_pliki(z) && o != NULL) {
        c1_wyslij(&k, c1_komunikat_nowy(C1_KOM_STREFA_UPUSC, 0, z, 0, 0, 0, 0));
        plik_id_do_strefy(id, z, C1_PS_TRYB_UPUSC);
    } else {
        plik_id_do_strefy(id, z, C1_PS_TRYB_OTWORZ);
    }
    if (o != NULL)
        c1_wyslij(&k, c1_komunikat_nowy(C1_KOM_AKTYWUJ_OKNO, o->id, 0, 0, 0, 0, 0));
}

/* ---- the panel ---- */

/* The files in the order shown: the ones to save first; how many rows. */
static int wiersze(int *w)
{
    const struct okno_plikow *o = &okna[strefa];
    int n = 0;
    for (int zapisane = 0; zapisane <= 1; zapisane++)
        for (int i = 0; i < o->n && n < WIERSZY; i++)
            if ((o->p[i].gdzie != C1_POB_GDZIE_NIGDZIE) == zapisane)
                w[n++] = i;
    return n;
}

static int32_t wys(void)
{
    int w[WIERSZY], n = wiersze(w);
    return LISTA_Y + (n > 0 ? n * WIERSZ + 8 : PUSTO) + DOL;
}

static struct c1_przycisk p_dodaj(void)
{
    struct c1_przycisk p = { PAD, wys() - DOL + 14, 0, 36, etykieta_dodaj(strefa), C1_PRZ_GLOWNY };
    p.w = c1_tekst_szer(C1_CZ_TEKST_MOCNA, p.etykieta) + 32;
    return p;
}

static struct c1_przycisk p_zapisz(int wiersz)
{
    struct c1_przycisk p = { 0, LISTA_Y + wiersz * WIERSZ + 7, 0, 32, T("Zapisz w Plikach"), C1_PRZ_ZWYKLY };
    p.w = c1_tekst_szer(C1_CZ_MALA_MOCNA, p.etykieta) + 24;
    p.x = SZER - PAD - p.w;
    return p;
}

static void opis(const struct plik_okna *f, char *b, size_t n)
{
    static const char *const gdzie[] = { [C1_POB_GDZIE_POBRANE] = TS("Pobrane"), [C1_POB_GDZIE_ORYGINAL] = TS("W oryginale"),
                                         [C1_POB_GDZIE_OBOK] = TS("Obok oryginału"),
                                         [C1_POB_GDZIE_WYBRANE] = TS("W wybranym folderze") };
    struct c1_data d;
    if (f->gdzie == C1_POB_GDZIE_NIGDZIE) {
        snprintf(b, n, "%s", f->zapisuje ? T("Zapisuję…") : T("Jest tylko w programie"));
        return;
    }
    c1_czas_lokalny(f->czas, &d);
    snprintf(b, n, T("%s · zapisano o %d:%02d"), c1_t(gdzie[f->gdzie]), d.godzina, d.minuta);
}

enum c1_ikona ikona_typu(int typ)
{
#define X_IKONA(n, nr, opis, ik, ...) case nr: return C1_IK_##ik;
    switch (typ) {
        C1_TYPY(X_IKONA)
    default:
        return C1_IK_PLIK;
    }
#undef X_IKONA
}

static void rysuj_wiersz(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y, int i, const struct plik_okna *f)
{
    int32_t wy = y + LISTA_Y + i * WIERSZ, szer = SZER - 2 * PAD - 34;
    char t[96], el[16];
    int zapisany = f->gdzie != C1_POB_GDZIE_NIGDZIE;
    if (zapisany && hover == i)
        c1_zaokraglony(o, (float)x + 8, (float)wy, SZER - 16, WIERSZ, 8, c1_kolor(m->najechanie, 255));
    c1_ikona(o, ikona_typu(f->typ), (float)x + PAD + 2, (float)wy + 13, 20, c1_kolor(m->tekst2, 255));
    if (!zapisany && !f->zapisuje) {
        struct c1_przycisk p = p_zapisz(i);
        szer -= p.w + 12;
        p.x += x, p.y += y;
        c1_przycisk(o, m, &p, C1_CZ_MALA_MOCNA, hover == M_ZAPISZ + i, 1);
    }
    c1_tekst(o, C1_CZ_TEKST, x + PAD + 34, wy + 20, f->nazwa, c1_kolor(m->tekst, 255), szer);
    opis(f, t, sizeof t);
    c1_tekst(o, C1_CZ_MALA, x + PAD + 34, wy + 38, t, c1_kolor(m->tekst2, 255), szer);
    snprintf(el, sizeof el, "plik %d", (int)f->nr); /* c1: opis ekranu */
    c1_el(C1_EL_WIERSZ, el, x + 8, wy, SZER - 16, WIERSZ, zapisany ? C1_EL_WYBRANY : 0);
}

static void rysuj(struct c1_obraz *o, const struct c1_motyw *m, int32_t x, int32_t y)
{
    int w[WIERSZY], n = wiersze(w);
    int32_t h = wys();
    struct c1_przycisk p = p_dodaj();
    c1_cien(o, (float)x, (float)y, SZER, (float)h, 14, 4, 16, 60);
    c1_zaokraglony(o, (float)x, (float)y, SZER, (float)h, 14, c1_kolor(m->tlo, m->panel_alfa));
    c1_obrys(o, (float)x, (float)y, SZER, (float)h, 14, 1.0f, c1_kolor(m->tekst, 22));
    c1_tekst(o, C1_CZ_TEKST_MOCNA, x + PAD, y + 31, T("Pliki w tym oknie"), c1_kolor(m->tekst, 255), SZER - 2 * PAD);
    for (int i = 0; i < n; i++)
        rysuj_wiersz(o, m, x, y, i, &okna[strefa].p[w[i]]);
    if (n == 0)
        c1_tekst(o, C1_CZ_MALA, x + PAD, y + LISTA_Y + 18,
                 T("Tu pojawią się pliki zapisane i pobrane w tym oknie."), c1_kolor(m->tekst2, 255), SZER - 2 * PAD);
    c1_prostokat(o, x + PAD, y + h - DOL, SZER - 2 * PAD, 1, c1_kolor(m->tekst, 22));
    p.x += x, p.y += y;
    c1_przycisk(o, m, &p, C1_CZ_TEKST_MOCNA, hover == M_DODAJ, 1);
}

static void loguj(int32_t x, int32_t y)
{
    int w[WIERSZY], n = wiersze(w);
    struct c1_przycisk p = p_dodaj();
    c1_log(TAG, "panel plików: sesja %d, plików %d (do zapisania %d); Dodaj %d,%d", strefa, n, do_zapisania(strefa),
           x + p.x + p.w / 2, y + p.y + p.h / 2);
}

static int pod(int32_t x, int32_t y)
{
    int w[WIERSZY], n = wiersze(w), i = (y - LISTA_Y) / WIERSZ;
    struct c1_przycisk p = p_dodaj();
    if (c1_przycisk_pod(&p, 1, x, y) == 0)
        return M_DODAJ;
    if (y < LISTA_Y || i >= n || x < 8 || x >= SZER - 8)
        return M_BRAK;
    if (okna[strefa].p[w[i]].gdzie != C1_POB_GDZIE_NIGDZIE)
        return i;
    p = p_zapisz(i);
    return !okna[strefa].p[w[i]].zapisuje && c1_przycisk_pod(&p, 1, x, y) == 0 ? M_ZAPISZ + i : M_BRAK;
}

int okno_wybiera(void)
{
    return wybierana != 0;
}

static void dodaj_plik(void)
{
    kontekst_zamknij();
    if (prosba_trwa()) /* its program has "Wybór pliku" open already */
        return;
    wybierana = strefa;
    c1_log(TAG, "panel plików: sesja %d — plik z Plików", strefa);
    plik_wybierz_dla(strefa);
}

static void wskaznik(int rodzaj, int przycisk, int32_t x, int32_t y)
{
    int w[WIERSZY], nad = rodzaj == C1_WSK_WYJSCIE ? M_BRAK : pod(x, y);
    if (nad != hover) {
        hover = nad;
        kontekst.brudna = 1;
    }
    if (rodzaj == C1_WSK_WCISNIECIE && (x < 0 || y < 0 || x >= SZER || y >= wys())) {
        kontekst_zamknij();
        return;
    }
    if (rodzaj != C1_WSK_PUSZCZENIE || przycisk != C1_PRZYCISK_LEWY || nad == M_BRAK)
        return;
    wiersze(w);
    if (nad == M_DODAJ) {
        dodaj_plik();
    } else if (nad >= M_ZAPISZ) {
        struct plik_okna *f = &okna[strefa].p[w[nad - M_ZAPISZ]];
        c1_log(TAG, "panel plików: sesja %d, plik %d — zapisz w Plikach", strefa, (int)f->nr);
        f->zapisuje = 1;
        kontekst.brudna = 1;
        pobranie_zapisz(strefa, f);
    } else {
        otworz_pliki(okna[strefa].p[w[nad]].id, C1_PLIKI_MIEJSCE);
        kontekst_zamknij();
    }
}

/* c1: opis ekranu */
static const struct okienko_wlasne okienko = { rysuj, loguj, wskaznik, "Pliki w oknie", 0 };

/* ekran: the button "Pliki" of zone m->a was clicked; (m->b, m->c): the middle of its bottom edge. */
void okno_pliki_klik(const struct c1_komunikat *m)
{
    int32_t x = m->b - SZER / 2, prawa = k.szer_ekranu - SZER - 8;
    if (zamknieta_strefa == m->a && c1_teraz() - zamkniety < PONOWNIE_S)
        return; /* this click closed it */
    strefa = m->a;
    otwarty = 1;
    hover = M_BRAK;
    kontekst_wlasne(&okienko, 0, x < 8 ? 8 : x > prawa ? prawa : x, m->c + 8);
    powiedz(strefa, 0);
}

/* Every loop: the panel closed since (a press anywhere, another menu) — its button is not pressed any more. */
void okno_pliki_okresowe(void)
{
    if (!otwarty || kontekst_pokazuje(&okienko))
        return;
    otwarty = 0;
    zamkniety = c1_teraz();
    zamknieta_strefa = strefa;
    powiedz(strefa, 0);
}
