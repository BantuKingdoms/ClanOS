/* C1 — host test of the user's files (0.8.0, ADR 0029): names, types and the entry layout (c1_dokument.c),
 * folders, content in pieces, Kosz with its 30 days (skarbiec dokumenty.c, objects in memory) and the table of
 * rights of the channel (dok_kanal.c over a real socketpair: what Pliki, the desktop and others may do), the access
 * an application gets after a gesture and the file picker (dostep.c, 0.8.0 step 2, ADR 0030). The parts: test_dokumenty.h. */
#define C1_TEST_GLOWNY
#include "test_dokumenty.h"

struct c1_dok_wpis wybrane[C1_DOK_MAKS];
struct c1_komunikat do_nadz; /* what skarbiec last told nadzorca (main.c sends it on its control channel) */

void do_nadzorcy(struct c1_komunikat m)
{
    do_nadz = m;
}

int do_nadz_fd = -1; /* 0.11.0 step 3: SKARB_DO_STREFY's memfd (the entry) */
void do_nadzorcy_z(struct c1_komunikat m, int fd)
{
    do_nadz = m;
    if (do_nadz_fd >= 0)
        close(do_nadz_fd);
    do_nadz_fd = fd >= 0 ? dup(fd) : -1;
}

/* skarbiec's main.c (its queue of what a client has not taken: test_skarb_zalegle): straight to the channel here */
void do_klienta(int fd, struct c1_komunikat m, int przekaz)
{
    c1_kanal_wyslij(fd, &m, sizeof m, przekaz);
}

int nazwa(const char *s)
{
    return c1_dok_nazwa_poprawna(s, strlen(s));
}

static int z_tekstu(const char *t, const char *oczekiwana)
{
    char n[C1_DOK_NAZWA];
    memset(n, 'X', sizeof n);
    c1_dok_nazwa_z_tekstu(t, strlen(t), n);
    return strcmp(n, oczekiwana) == 0 && c1_dok_nazwa_poprawna(n, strlen(n));
}

/* Notatki (ADR 0030): the name of a note's file follows its first line. */
static void test_nazwa_z_tekstu(void)
{
    char dlugi[200], oczek[60];
    EXPECT(z_tekstu("Lista: zakupy?\nmleko", "Lista zakupy") && z_tekstu("\n\n   Raport  2026  \nx", "Raport 2026"));
    EXPECT(z_tekstu("", "Notatka") && z_tekstu("...", "Notatka") && z_tekstu("  \n\t\n", "Notatka") && z_tekstu("a/b\\c|d", "abcd"));
    EXPECT(z_tekstu("Plan.", "Plan") && z_tekstu("Zażółć C1", "Zażółć C1") && z_tekstu("<>:*?", "Notatka"));
    EXPECT(z_tekstu("zdjecie\xe2\x80\xae" "gpj", "Notatka")); /* a name read backwards: never */
    memset(dlugi, 0, sizeof dlugi);
    for (int i = 0; i < 60; i++)
        memcpy(dlugi + 2 * i, "\xc5\xbc", 2); /* ż: 48 bytes = 24 whole letters */
    memcpy(oczek, dlugi, 48);
    oczek[48] = '\0';
    EXPECT(z_tekstu(dlugi, oczek));
    memset(dlugi, 'a', 47);
    memcpy(dlugi + 47, "\xc5\xbcxyz", 6); /* the 48th byte is half of ż: without it */
    dlugi[53] = '\0';
    memcpy(oczek, dlugi, 47);
    oczek[47] = '\0';
    EXPECT(z_tekstu(dlugi, oczek));
    EXPECT(c1_dok_nazwa_pasuje("Lista", "Lista") && c1_dok_nazwa_pasuje("Lista (2)", "Lista") &&
           c1_dok_nazwa_pasuje("Lista (12)", "Lista"));
    EXPECT(!c1_dok_nazwa_pasuje("Lista (x)", "Lista") && !c1_dok_nazwa_pasuje("Lista 2", "Lista") &&
           !c1_dok_nazwa_pasuje("Lista (2) ", "Lista") && !c1_dok_nazwa_pasuje("Lis", "Lista") &&
           !c1_dok_nazwa_pasuje("Lista ()", "Lista") && !c1_dok_nazwa_pasuje("Listaa", "Lista"));
}

static void test_nazwy(void)
{
    char dluga[200];
    EXPECT(nazwa("Raport 2026.txt") && nazwa("Zażółć gęślą jaźń") && nazwa("a") && nazwa(".ukryty"));
    EXPECT(!nazwa("") && !nazwa("a/b") && !nazwa("a\\b") && !nazwa("c:") && !nazwa("x*") && !nazwa("?") &&
           !nazwa("\"") && !nazwa("<a>") && !nazwa("a|b"));
    EXPECT(!nazwa(" a") && !nazwa("a ") && !nazwa("a.") && !nazwa("a\tb") && !nazwa("a\nb") && !nazwa("\x7f"));
    EXPECT(!nazwa("\xc0\x80") && !nazwa("\xe0\x80\x80") && !nazwa("\xed\xa0\x80") && !nazwa("\xc5") && !nazwa("\xff"));
    EXPECT(!nazwa("zdjecie\xe2\x80\xae" "gpj.exe")); /* U+202E: the name would read backwards */
    EXPECT(!nazwa("a\xc2\x85")); /* C1 control */
    memset(dluga, 'x', sizeof dluga);
    EXPECT(c1_dok_nazwa_poprawna(dluga, 127) && !c1_dok_nazwa_poprawna(dluga, 128));
    EXPECT(c1_dok_nazwy_rowne("Nowy Folder", "nowy folder") && c1_dok_nazwy_rowne("ŁÓDŹ", "łódź") &&
           c1_dok_nazwy_rowne("Ąę", "ąĘ") && !c1_dok_nazwy_rowne("a", "b") && !c1_dok_nazwy_rowne("ab", "a"));
}

static struct c1_dok_wpis przyklad(void)
{
    struct c1_dok_wpis w;
    memset(&w, 0, sizeof w);
    w.id = 100;
    w.rodzic = C1_FOLDER_DOKUMENTY;
    w.rodzaj = C1_DOK_PLIK;
    w.typ = C1_TYP_TEKST;
    w.pochodzenie = C1_POCH_C1;
    w.tworca = C1_PROFIL_PLIKI;
    w.generacja = 3;
    w.rozmiar = 5;
    w.utworzono = T0;
    w.zmieniono = T0 + 1;
    strcpy(w.nazwa, "list.txt");
    return w;
}

static void test_wpis(void)
{
    struct c1_dok_wpis w = przyklad(), r;
    uint8_t b[C1_DOK_WPIS_BAJTY], z[C1_DOK_WPIS_BAJTY];
    static uint8_t lista[C1_DOK_LISTA_NAGL + 3 * C1_DOK_WPIS_BAJTY];
    struct c1_dok_wpis trzy[3], wynik[3];
    uint32_t kosz = 9;
    size_t dl;
    c1_dok_wpis_zapisz(&w, b);
    EXPECT(c1_dok_wpis_czytaj(b, &r) == 0 && memcmp(&r, &w, sizeof w) == 0);
    /* every field out of range is refused */
    static const struct { int off; uint8_t v; } zle[] = { { 0, 5 }, { 4, 0 }, { 4, 50 }, { 8, 3 }, { 9, 0 }, { 9, 99 },
                                                         { 10, 0 }, { 10, 9 }, { 11, 0 }, { 11, 200 }, { 23, 1 }, { 31, 0x80 },
                                                         { 48, 0 }, { 48, '/' }, { 175, 'x' }, { 120, 'x' } };
    for (size_t i = 0; i < sizeof zle / sizeof zle[0]; i++) {
        memcpy(z, b, sizeof z);
        z[zle[i].off] = zle[i].v;
        EXPECT(c1_dok_wpis_czytaj(z, &r) != 0 && r.id == 0);
    }
    w.rodzaj = C1_DOK_FOLDER; /* a folder has no type, size or content */
    c1_dok_wpis_zapisz(&w, b);
    EXPECT(c1_dok_wpis_czytaj(b, &r) != 0);
    w.typ = 0;
    w.rozmiar = 0;
    w.generacja = 0;
    c1_dok_wpis_zapisz(&w, b);
    EXPECT(c1_dok_wpis_czytaj(b, &r) == 0);
    /* the list */
    trzy[0] = trzy[1] = trzy[2] = przyklad();
    trzy[1].id = 101;
    trzy[2].id = 102;
    dl = c1_dok_lista_zapisz(trzy, 3, 2, lista);
    EXPECT(dl == sizeof lista && c1_dok_lista_czytaj(lista, dl, wynik, 3, &kosz) == 3 && kosz == 2 && wynik[2].id == 102);
    EXPECT(c1_dok_lista_czytaj(lista, dl - 1, wynik, 3, &kosz) < 0 && c1_dok_lista_czytaj(lista, dl, wynik, 2, &kosz) < 0);
    trzy[2].id = 100; /* the same number twice */
    c1_dok_lista_zapisz(trzy, 3, 2, lista);
    EXPECT(c1_dok_lista_czytaj(lista, dl, wynik, 3, &kosz) < 0);
    lista[12] = 1;
    EXPECT(c1_dok_lista_czytaj(lista, C1_DOK_LISTA_NAGL, wynik, 3, &kosz) < 0);
}

/* ---- dokumenty.c over objects in memory ---- */

int czytaj_bufor(void *ctx, uint64_t od, void *buf, uint32_t n)
{
    const struct bufor *b = ctx;
    if (od + n > b->dl)
        return -1;
    memcpy(buf, b->dane + od, n);
    return 0;
}
int pisz_bufor(void *ctx, const void *buf, uint32_t n)
{
    struct bufor *b = ctx;
    memcpy(b->wy + b->dl, buf, n);
    b->dl += n;
    return 0;
}

uint32_t nowy(uint32_t folder, int rodzaj, const char *n, const uint8_t *dane, uint64_t dl, int64_t t)
{
    struct bufor b = { dane, NULL, dl };
    struct dok_zrodlo z = { czytaj_bufor, &b, dl };
    uint32_t id = 0;
    int r = dok_nowy(folder, rodzaj, n, strlen(n), rodzaj == C1_DOK_PLIK ? &z : NULL, C1_PROFIL_PLIKI, C1_POCH_C1, t, &id);
    return r == 0 ? id : 0;
}

/* Counts the objects of entries and content (m…, t…); skarbiec keeps a few more of its own (the time seen…). */
static void licz(const char *n, void *ctx)
{
    if (n[0] == 'm' || n[0] == 't')
        (*(int *)ctx)++;
}
int obiektow(void)
{
    int n = 0;
    ob_kazdy(C1_WL_DOKUMENTY, licz, &n);
    return n;
}

static void test_tresc(void)
{
    uint64_t dl = 2 * C1_DOK_KAWALEK + 12345, ile = 0;
    uint8_t *dane = malloc(dl), *wy = malloc(dl);
    struct bufor b = { NULL, wy, 0 };
    struct dok_cel c = { pisz_bufor, &b };
    uint32_t id;
    for (uint64_t i = 0; i < dl; i++)
        dane[i] = (uint8_t)(i * 7 + (i >> 11));
    dane[0] = 0xff, dane[1] = 0xd8, dane[2] = 0xff;
    dok_wczytaj(T0);
    id = nowy(C1_FOLDER_OBRAZY, C1_DOK_PLIK, "zdjęcie.jpg", dane, dl, T0);
    EXPECT(id >= C1_DOK_PIERWSZY && dok_wpis(id)->typ == C1_TYP_JPEG && dok_wpis(id)->rozmiar == dl);
    EXPECT(obiektow() == 1 + 3); /* the entry and three pieces */
    EXPECT(dok_czytaj_tresc(id, 0, dl + 99, &c, &ile) == 0 && ile == dl && memcmp(wy, dane, dl) == 0);
    b.dl = 0;
    EXPECT(dok_czytaj_tresc(id, 0, 100, &c, &ile) == 0 && ile == 100 && b.dl == 100); /* a preview: the start only */
    {
        struct bufor nb = { (const uint8_t *)"krótko", NULL, 7 };
        struct dok_zrodlo z = { czytaj_bufor, &nb, 7 };
        EXPECT(dok_zapisz_tresc(id, &z, T0 + 5) == 0 && dok_wpis(id)->typ == C1_TYP_TEKST && dok_wpis(id)->generacja == 2);
        EXPECT(obiektow() == 2); /* the old pieces are gone */
        b.dl = 0;
        EXPECT(dok_czytaj_tresc(id, 0, 1000, &c, &ile) == 0 && ile == 7 && memcmp(wy, "krótko", 7) == 0);
    }
    { /* a source that fails half way: nothing changes, no pieces left behind */
        struct bufor zb = { dane, NULL, dl - 1 };
        struct dok_zrodlo z = { czytaj_bufor, &zb, dl };
        EXPECT(dok_zapisz_tresc(id, &z, T0 + 6) != 0 && dok_wpis(id)->generacja == 2 && obiektow() == 2);
    }
    free(dane);
    free(wy);
}

static void test_foldery(void)
{
    uint32_t a, a2, p1, p2, g[C1_DOK_GLEBOKOSC + 1];
    int i;
    dok_wczytaj(T0);
    a = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, "Nowy folder", NULL, 0, T0);
    a2 = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, "nowy FOLDER", NULL, 0, T0);
    EXPECT(a && a2 && strcmp(dok_wpis(a2)->nazwa, "nowy FOLDER (2)") == 0);
    p1 = nowy(a, C1_DOK_PLIK, "list.txt", (const uint8_t *)"x", 1, T0);
    p2 = nowy(a, C1_DOK_PLIK, "List.txt", (const uint8_t *)"y", 1, T0);
    EXPECT(p1 && p2 && strcmp(dok_wpis(p2)->nazwa, "List (2).txt") == 0);
    EXPECT(dok_zmien_nazwe(p2, "LIST.TXT", 8, 0, T0) == C1_DOK_BLAD_ZAJETA);
    EXPECT(dok_zmien_nazwe(p2, "zły/znak", 10, 0, T0) == C1_DOK_BLAD_NAZWA);
    EXPECT(dok_zmien_nazwe(p2, "Plan.txt", 8, 0, T0) == 0 && strcmp(dok_wpis(p2)->nazwa, "Plan.txt") == 0);
    EXPECT(dok_zmien_nazwe(C1_FOLDER_PULPIT, "X", 1, 0, T0) == C1_DOK_BLAD_BRAK); /* standard folders stay */
    EXPECT(nowy(p1, C1_DOK_PLIK, "w pliku", NULL, 0, T0) == 0);                /* a file is not a folder */
    EXPECT(nowy(77, C1_DOK_PLIK, "nigdzie", NULL, 0, T0) == 0);
    /* moving: never into itself or deeper inside itself */
    g[0] = nowy(a, C1_DOK_FOLDER, "g0", NULL, 0, T0);
    EXPECT(dok_przenies(a, a, 0, T0) == C1_DOK_BLAD_MIEJSCE && dok_przenies(a, g[0], 0, T0) == C1_DOK_BLAD_MIEJSCE);
    EXPECT(dok_przenies(p1, C1_FOLDER_PULPIT, 0, T0) == 0 && dok_wpis(p1)->rodzic == C1_FOLDER_PULPIT);
    EXPECT(dok_przenies(p2, C1_FOLDER_PULPIT, 0, T0) == 0);
    /* depth: a (1) / g0 (2) / … up to 8 levels */
    for (i = 1; i < C1_DOK_GLEBOKOSC - 1; i++)
        g[i] = nowy(g[i - 1], C1_DOK_FOLDER, "g", NULL, 0, T0);
    EXPECT(g[C1_DOK_GLEBOKOSC - 2] != 0);
    EXPECT(nowy(g[C1_DOK_GLEBOKOSC - 2], C1_DOK_FOLDER, "za głęboko", NULL, 0, T0) == 0);
    EXPECT(nowy(g[C1_DOK_GLEBOKOSC - 2], C1_DOK_PLIK, "plik może", NULL, 0, T0) != 0);
    EXPECT(dok_przenies(a2, g[C1_DOK_GLEBOKOSC - 2], 0, T0) == C1_DOK_BLAD_MIEJSCE);
    /* a taken name (0.8.2 step 6): refused, or "Zachowaj oba" — " (2)" */
    EXPECT(nowy(C1_FOLDER_MUZYKA, C1_DOK_PLIK, "Utwór.txt", NULL, 0, T0) != 0);
    i = (int)nowy(C1_FOLDER_WIDEO, C1_DOK_PLIK, "utwór.TXT", NULL, 0, T0);
    EXPECT(i != 0 && dok_przenies((uint32_t)i, C1_FOLDER_WIDEO, 0, T0) == 0); /* already there: nothing to do */
    EXPECT(dok_przenies((uint32_t)i, C1_FOLDER_MUZYKA, 0, T0) == C1_DOK_BLAD_ZAJETA && dok_wpis((uint32_t)i)->rodzic == C1_FOLDER_WIDEO);
    EXPECT(dok_przenies((uint32_t)i, C1_FOLDER_MUZYKA, 1, T0) == 0 && strcmp(dok_wpis((uint32_t)i)->nazwa, "utwór (2).TXT") == 0 &&
           dok_wpis((uint32_t)i)->rodzic == C1_FOLDER_MUZYKA);
}

static void test_kosz(void)
{
    uint32_t f, w, p, inny;
    dok_wczytaj(T0);
    dok_oproznij_kosz();
    f = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, "Projekt", NULL, 0, T0);
    w = nowy(f, C1_DOK_PLIK, "w środku.txt", (const uint8_t *)"abc", 3, T0);
    p = nowy(C1_FOLDER_PULPIT, C1_DOK_PLIK, "na pulpicie.txt", NULL, 0, T0);
    EXPECT(dok_do_kosza(f, T0 + 10) == 0 && dok_w_koszu() == 1 && !dok_widoczny(f) && !dok_widoczny(w));
    EXPECT(dok_zmien_nazwe(w, "inna", 4, 0, T0) == C1_DOK_BLAD_BRAK); /* inside Kosz: no changes */
    EXPECT(nowy(f, C1_DOK_PLIK, "do kosza", NULL, 0, T0) == 0);
    EXPECT(dok_usun_na_zawsze(p) == C1_DOK_BLAD_BRAK); /* only from Kosz */
    inny = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, "Projekt", NULL, 0, T0); /* the name is free again */
    EXPECT(inny && strcmp(dok_wpis(inny)->nazwa, "Projekt") == 0);
    EXPECT(dok_przywroc(f, 0) == 0 && dok_widoczny(w) && strcmp(dok_wpis(f)->nazwa, "Projekt (2)") == 0);
    /* restored when its folder is in Kosz: to Dokumenty */
    EXPECT(dok_do_kosza(w, T0) == 0 && dok_do_kosza(f, T0) == 0 && dok_przywroc(w, 0) == 0 &&
           dok_wpis(w)->rodzic == C1_FOLDER_DOKUMENTY && dok_widoczny(w));
    /* restored where it was dropped (0.8.2 step 6): a visible folder, never one in Kosz, nor inside itself */
    EXPECT(dok_do_kosza(w, T0) == 0 && dok_przywroc(w, f) == C1_DOK_BLAD_MIEJSCE && dok_przywroc(w, 77) == C1_DOK_BLAD_MIEJSCE);
    EXPECT(dok_przywroc(w, C1_FOLDER_WIDEO) == 0 && dok_wpis(w)->rodzic == C1_FOLDER_WIDEO && dok_widoczny(w));
    EXPECT(dok_przywroc(f, f) == C1_DOK_BLAD_MIEJSCE && dok_wpis(f)->kosz != 0);
    /* 30 days, by the clock; a clock moved back deletes nothing */
    EXPECT(dok_przeterminowane(T0 + 29 * DZIEN) == 0 && dok_wpis(f) != NULL);
    EXPECT(dok_przeterminowane(T0 - 5 * DZIEN) == 0 && dok_wpis(f) != NULL);
    EXPECT(dok_przeterminowane(T0 + 30 * DZIEN) == 1 && dok_wpis(f) == NULL && dok_w_koszu() == 0);
    EXPECT(dok_do_kosza(p, T0) == 0 && dok_do_kosza(inny, T0) == 0 && dok_oproznij_kosz() == 0 && dok_w_koszu() == 0 &&
           dok_wpis(p) == NULL);
}

int dok_kazdy(const struct c1_dok_wpis *w)
{
    (void)w;
    return 1;
}

static void test_wczytanie(void)
{
    uint8_t smieci[C1_DOK_WPIS_BAJTY];
    uint32_t id, n0;
    int n, i, ten_sam = 1;
    dok_wczytaj(T0);
    n = dok_wybierz(dok_kazdy, wybrane);
    dok_wczytaj(T0); /* loading again changes nothing (the deepest folders and files included) */
    for (i = 0; i < n; i++)
        ten_sam &= dok_wpis(wybrane[i].id) != NULL && dok_wpis(wybrane[i].id)->rodzic == wybrane[i].rodzic;
    EXPECT(n > 10 && ten_sam);
    id = nowy(C1_FOLDER_POBRANE, C1_DOK_PLIK, "zostaje.txt", (const uint8_t *)"treść", 6, T0);
    n0 = (uint32_t)obiektow();
    memset(smieci, 0x41, sizeof smieci);
    ob_zapisz(C1_WL_DOKUMENTY, "m5000", smieci, sizeof smieci);  /* a damaged entry */
    ob_zapisz(C1_WL_DOKUMENTY, "t4242g1k0", "x", 1);             /* a piece without an entry */
    ob_zapisz(C1_WL_DOKUMENTY, "t100g99k0", "x", 1);             /* a piece of an old generation */
    dok_wczytaj(T0 + 1);
    EXPECT(dok_wpis(id) != NULL && strcmp(dok_wpis(id)->nazwa, "zostaje.txt") == 0 && dok_wpis(5000) == NULL);
    EXPECT((uint32_t)obiektow() == n0 + 1); /* the pieces went, the refused entry stays untouched */
    ob_usun(C1_WL_DOKUMENTY, "m5000");
}

int main(void)
{
    test_nazwy();
    test_nazwa_z_tekstu();
    test_typy();
    test_kodowania();
    test_wpis();
    test_tresc();
    test_foldery();
    test_kosz();
    test_wczytanie();
    test_prawa();
    test_zapis_w_toku();
    test_dostep();
    test_naprawa();
    test_folder_aplikacji();
    test_nazwa_popraw();
    test_nazwy_podrobki();
    test_nazwy_wolne();
    test_licznik_kosza();
    test_zegar();
    test_zegar_z_internetu();
    test_limit_dostepu();
    test_duzo_wpisow();
    test_rezerwa();
    test_podzial();
    test_typy_ponownie();
    return C1_TEST_KONIEC("test_dokumenty");
}
