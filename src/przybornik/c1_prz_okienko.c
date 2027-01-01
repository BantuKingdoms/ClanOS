/* C1 przybornik — the windows after a drop (c1_przeciaganie.h): the question or the refusal, a name taken in the
 * target. Apart from the table (c1_przeciaganie.c) because they need the menu (c1_menu) — ekran draws the signs only. */
#include <stdio.h>

#include "c1_jezyk.h"
#include "c1_liczba.h"
#include "c1_przeciaganie.h"

void c1_prz_okienko(struct c1_menu *m, const struct c1_prz_ocena *o)
{
    c1_menu_zacznij(m, C1_MENU_SZER_PYTANIE);
    c1_menu_tekst(m, o->tekst)->mocna = 1;
    if (o->opis[0] != '\0')
        c1_menu_tekst(m, o->opis);
    c1_menu_kreska(m);
    if (o->dzialanie != C1_PD_ODMOWA) {
        c1_menu_dodaj(m, T("Przenieś do Kosza"), C1_PO_TAK, 0)->mocna = 1;
        c1_menu_dodaj(m, T("Anuluj"), C1_PO_ANULUJ, 0);
    } else {
        c1_menu_dodaj(m, "OK", C1_PO_OK, 0)->mocna = 1;
    }
}

void c1_prz_okienko_nazwa(struct c1_menu *m, const char *cel, const char *nazwa, int zajetych, int ile)
{
    char t[256];
    c1_menu_zacznij(m, C1_MENU_SZER_PYTANIE);
    if (zajetych == 1)
        snprintf(t, sizeof t, T("W „%s” jest już „%s”."), cel, nazwa);
    else
        snprintf(t, sizeof t, T("W „%s” %s już %d %s o tych samych nazwach."), cel, c1_odmiana(zajetych, TS("jest"), TS("są"), TS("jest")),
                 zajetych, c1_odmiana(zajetych, TS("element"), TS("elementy"), TS("elementów")));
    c1_menu_tekst(m, t)->mocna = 1;
    c1_menu_tekst(m, zajetych == 1 ? T("„Zachowaj oba”: przenoszony dostanie numer, np. „nazwa (2)”.")
                                   : T("„Zachowaj oba”: przenoszone dostaną numery, np. „nazwa (2)”."));
    c1_menu_kreska(m);
    c1_menu_dodaj(m, T("Zachowaj oba"), C1_PO_ZACHOWAJ, 0)->mocna = 1;
    if (ile > zajetych) /* the others go on */
        snprintf(t, sizeof t, zajetych == 1 ? T("Pomiń ten") : T("Pomiń te %d"), zajetych);
    else
        snprintf(t, sizeof t, T("Pomiń"));
    c1_menu_dodaj(m, t, C1_PO_POMIN, 0);
    c1_menu_dodaj(m, T("Anuluj"), C1_PO_ANULUJ, 0);
}
