/* C1 — host test of the two languages (0.28.0, ADR 0100): c1_jezyk.c over the table of this very build
 * (scripts/locales.py → build/gen/c1_jezyk_dane.c), the nouns after numbers, how numbers and dates are written.
 * That no text is without its pair, scripts/locales.py checks itself (the build stops). */
#include <stdio.h>
#include <string.h>

#include "c1_data.h"
#include "c1_jezyk.h"
#include "c1_jezyk_dane.h"
#include "c1_test_host.h"

static int rowne(const char *a, const char *b)
{
    if (strcmp(a, b) != 0)
        fprintf(stderr, "  jest „%s”, ma być „%s”\n", a, b);
    return strcmp(a, b) == 0;
}

static void teksty(void)
{
    static const char *const uzytkownika = "Zdjęcia z wakacji";
    c1_jezyk_ustaw(C1_JEZYK_POLSKI);
    EXPECT(c1_jezyk() == C1_JEZYK_POLSKI && rowne(T("Ustawienia"), "Ustawienia"));
    c1_jezyk_ustaw(C1_JEZYK_ANGIELSKI);
    EXPECT(c1_jezyk() == C1_JEZYK_ANGIELSKI && rowne(T("Ustawienia"), "Settings"));
    EXPECT(rowne(T("Pliki"), "Files") && rowne(T("Kosz"), "Trash") && rowne(T("Anuluj"), "Cancel"));
    /* a text that is not in the table, an empty one, none: as they are (never a crash, never another text) */
    EXPECT(c1_t(uzytkownika) == uzytkownika);
    EXPECT(rowne(c1_t(""), "") && c1_t(NULL) == NULL);
    EXPECT(rowne(c1_tk("nie ma takiego kontekstu", "Pliki"), "Pliki"));
    /* a name: the user's own stays, C1's is translated */
    EXPECT(rowne(c1_t_nazwa("", TS("Ogólna")), "General") && rowne(c1_t_nazwa("Ogólna", TS("Ogólna")), "General"));
    EXPECT(rowne(c1_t_nazwa("Praca", TS("Ogólna")), "Praca"));
    /* what the tests look for on an English screen: a Polish letter, a text of the table drawn without c1_t */
    EXPECT(c1_jezyk_polski_tekst("Zdjęcia") && c1_jezyk_polski_tekst("ŻÓŁW") && c1_jezyk_polski_tekst("Ustawienia"));
    EXPECT(!c1_jezyk_polski_tekst("Settings") && !c1_jezyk_polski_tekst("Café 50 % · Wi-Fi…") && !c1_jezyk_polski_tekst(""));
    EXPECT(!c1_jezyk_polski_tekst(NULL));
    EXPECT(c1_jezyk_polski_tekst("7.0 MB z 9.0 MB") && !c1_jezyk_polski_tekst("7.0 MB of 9.0 MB"));
    EXPECT(c1_jezyk_angielski_tekst("Settings") && !c1_jezyk_angielski_tekst("Ustawienia") && !c1_jezyk_angielski_tekst("x"));
    /* a number outside the languages: Polish */
    c1_jezyk_ustaw(C1_JEZYK_MAKS + 1);
    EXPECT(c1_jezyk() == C1_JEZYK_POLSKI && !c1_jezyk_polski_tekst("Zdjęcia"));
    c1_jezyk_ustaw(-1);
    EXPECT(c1_jezyk() == C1_JEZYK_POLSKI && rowne(c1_t_nazwa("", TS("Ogólna")), "Ogólna"));
}

/* The table: sorted (the search halves it), every English text inside the block and ended. */
static void tabela(void)
{
    uint32_t i, za = 0;
    int kolejnosc = 1, w_srodku = 1;
    EXPECT(c1_angielski_n > 1000);
    for (i = 0; i < c1_angielski_n; i++) {
        kolejnosc &= i == 0 || c1_angielski[i - 1].skrot < c1_angielski[i].skrot;
        w_srodku &= c1_angielski[i].gdzie == za;
        za = c1_angielski[i].gdzie + (uint32_t)strlen(c1_angielski_teksty + c1_angielski[i].gdzie) + 1;
    }
    EXPECT(kolejnosc);
    EXPECT(w_srodku);
}

static const char *plikow(long n)
{
    return c1_odmiana(n, TS("plik"), TS("pliki"), TS("plików"));
}

static void liczby(void)
{
    c1_jezyk_ustaw(C1_JEZYK_POLSKI);
    EXPECT(rowne(plikow(1), "plik") && rowne(plikow(2), "pliki") && rowne(plikow(4), "pliki") && rowne(plikow(5), "plików"));
    EXPECT(rowne(plikow(0), "plików") && rowne(plikow(12), "plików") && rowne(plikow(22), "pliki") && rowne(plikow(112), "plików"));
    EXPECT(c1_znak_dziesietny() == ',' && c1_znak_tysiecy() == ' ');
    c1_jezyk_ustaw(C1_JEZYK_ANGIELSKI);
    EXPECT(rowne(plikow(1), "file") && rowne(plikow(0), "files") && rowne(plikow(2), "files") && rowne(plikow(21), "files"));
    EXPECT(c1_znak_dziesietny() == '.' && c1_znak_tysiecy() == ',');
    EXPECT(rowne(c1_odmiana_pl(3, TS("plik"), TS("pliki"), TS("plików")), "pliki")); /* the log stays Polish */
}

static void daty(void)
{
    char pl[32], en[32];
    const int64_t kiedy = 1794315780; /* 2026-11-10 13:03 UTC, 14:03 in Poland */
    c1_jezyk_ustaw(C1_JEZYK_POLSKI);
    c1_data_tekst(kiedy, pl, sizeof pl);
    c1_jezyk_ustaw(C1_JEZYK_ANGIELSKI);
    c1_data_tekst(kiedy, en, sizeof en);
    EXPECT(rowne(pl, "10.11.2026 14:03") && rowne(en, "10 Nov 2026, 14:03"));
}

int main(void)
{
    teksty();
    tabela();
    liczby();
    daty();
    return C1_TEST_KONIEC("test_jezyk");
}
