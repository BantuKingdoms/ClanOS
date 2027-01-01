/* C1 Ustawienia — Data i czas (0.32.12): clock seconds toggle, system time zone selector (c1_lista populated from
 * C1_MIASTA), static DST/zone hints, and network clock status. Offset labels in the list are season-independent
 * (c1_strefa_zakres_tekst) so reference screenshots stay stable year-round. Part of Ustawienia (ustawienia.h). */
#include <stdio.h>

#include "c1_czas.h"
#include "c1_jezyk.h"
#include "c1_lista.h"
#include "c1_log.h"
#include "ustawienia.h"

#define POLE_W 360
#define PODPIS_Y 14
#define POLE_Y 24
#define WSKAZOWKA_Y (POLE_Y + C1_LISTA_POLE_H + 22)

static struct c1_lista lista;
static int hover_seg = -1;

static int32_t blok_y(void)
{
    return seg_y() + SEG_H + 24;
}

static void lista_odswiez(void)
{
    int32_t y = blok_y() + POLE_Y;
    if (lista.nazwa == NULL)
        c1_lista_zacznij(&lista, T("Strefa czasowa"), TRESC_X, y, POLE_W);
    lista.nazwa = T("Strefa czasowa");
    lista.x = TRESC_X;
    lista.y = y;
    lista.szer = POLE_W;
    c1_lista_wiersze(&lista);
    for (int i = 0; i < c1_miasta_n; i++) {
        struct c1_lista_poz *p = c1_lista_dodaj(&lista, c1_t(c1_miasta[i].nazwa), c1_miasta[i].nr);
        c1_strefa_zakres_tekst(i, p->dopisek, sizeof p->dopisek);
    }
    c1_lista_wybierz(&lista, apl.k.ustawienia[C1_UST_STREFA_CZASU]);
}

void czas_rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    static const char *const tak_nie[] = { TS("Bez sekund"), TS("Z sekundami") };
    const struct c1_miasto *st = c1_strefa_czasu_opis();
    int32_t by = blok_y(), wy = by + WSKAZOWKA_Y, zy = wy + 48;
    char zegar[96];

    naglowek(o, m, T("Data i czas"));
    c1_segment(o, m, TRESC_X, seg_y(), SEG_W + 40, SEG_H, tak_nie, 2, apl.k.ustawienia[C1_UST_SEKUNDY], hover_seg);
    lista_odswiez();
    c1_tekst(o, C1_CZ_MALA, TRESC_X, by + PODPIS_Y, lista.nazwa, c1_kolor(m->tekst2, 255), 0);
    c1_lista_pole(o, m, &lista);
    c1_tekst(o, C1_CZ_MALA, TRESC_X, wy,
             st->letni != C1_LETNI_BRAK ? T("Czas letni ustawia się sam.") : T("W tej strefie nie ma czasu letniego."),
             c1_kolor(m->tekst3, 255), 0);
    c1_tekst(o, C1_CZ_MALA, TRESC_X, wy + 20, T("Przeglądarka i aplikacje ze Sklepu przyjmą nową strefę po otwarciu."),
             c1_kolor(m->tekst3, 255), 0);
    siec_zegar_tekst(zegar, sizeof zegar);
    c1_tekst(o, C1_CZ_MALA, TRESC_X, zy, zegar, c1_kolor(m->tekst3, 255), 0);
    zmienne("Zegar", zy - 16, 24);
    c1_lista_panel(o, m, &lista, apl.wys); /* last: over hints and clock status */
}

void czas_loguj(void)
{
    const struct c1_miasto *st = c1_strefa_czasu_opis();
    c1_log(TAG, "strefa czasowa: %s (%d)", st->klucz, st->nr);
}

int czas_otwarta(void)
{
    return sekcja == S_CZAS && lista.otwarta;
}

int czas_najechanie(int32_t x, int32_t y)
{
    int r = 0, seg;
    if (sekcja != S_CZAS || lista.nazwa == NULL)
        return 0;
    seg = x < 0 || lista.otwarta ? -1 : c1_segment_trafienie(TRESC_X, seg_y(), SEG_W + 40, SEG_H, 2, x, y);
    if (seg != hover_seg) {
        hover_seg = seg;
        r = 1;
    }
    r |= c1_lista_najechanie(&lista, x, y, apl.wys) != C1_LW_NIC;
    return r;
}

int czas_klik(int32_t x, int32_t y)
{
    int w = 0, seg;
    if (sekcja != S_CZAS || lista.nazwa == NULL)
        return 0;
    if (lista.otwarta) {
        enum c1_lista_wynik r = c1_lista_klik(&lista, x, y, apl.wys, &w);
        if (r == C1_LW_WYBRANA && w != apl.k.ustawienia[C1_UST_STREFA_CZASU]) {
            c1_log(TAG, "strefa czasowa: %s (%d)", c1_miasta[c1_strefa_czasu_indeks(w)].klucz, w);
            c1_wyslij(&apl.k, c1_komunikat_nowy(C1_KOM_USTAW, 0, C1_UST_STREFA_CZASU, w, 0, 0, 0));
        }
        c1_apl_odswiez(&apl);
        return 1;
    }
    if (c1_lista_klik(&lista, x, y, apl.wys, &w) != C1_LW_NIC) {
        c1_log(TAG, "lista „%s” otwarta", lista.nazwa);
        c1_apl_odswiez(&apl);
        return 1;
    }
    seg = c1_segment_trafienie(TRESC_X, seg_y(), SEG_W + 40, SEG_H, 2, x, y);
    if (seg >= 0) {
        c1_log(TAG, "zmiana ustawienia %d → %d", C1_UST_SEKUNDY, seg);
        c1_wyslij(&apl.k, c1_komunikat_nowy(C1_KOM_USTAW, 0, C1_UST_SEKUNDY, seg, 0, 0, 0));
        return 1;
    }
    return 0;
}

int czas_przewin(int32_t x, int32_t y, int wiersze)
{
    if (!czas_otwarta())
        return 0;
    c1_lista_przewin(&lista, x, y, wiersze, apl.wys);
    return 1;
}

int czas_zamknij(void)
{
    hover_seg = -1;
    return c1_lista_zamknij(&lista) != C1_LW_NIC;
}
