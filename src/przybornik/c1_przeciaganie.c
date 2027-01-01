/* C1 przybornik — dragging files and folders (c1_przeciaganie.h). */
#include <stdio.h>
#include <string.h>

#include "c1_dokument.h"
#include "c1_jezyk.h"
#include "c1_komunikat.h"
#include "c1_liczba.h"
#include "c1_przeciaganie.h"

/* The colours of the sign (the sketch of 2026-11-12): dark for a move, green for a copy, dark red for "no" — the same
 * in both themes (it lies over anything: the list, the wallpaper). */
#define ZN_PRZENIES 0x1f1e1cu
#define ZN_KOPIUJ 0x2f6b4fu
#define ZN_NIE 0x7a2e1cu

#define STALE TS("Nie możesz: foldery Pulpit, Dokumenty, Obrazy, Muzyka, Wideo i Pobrane są stałe.")
#define Z_KOSZA TS("Z Kosza możesz tylko przywrócić")
#define Z_KOSZA_JAK TS("Z Kosza możesz tylko przywrócić: upuść na folder albo kliknij „Przywróć”.")

/* THE TABLE: (source, target) → action; a refusal has its sign and its whole text (and maybe a small text under it).
 * A pair not listed: nothing happens. An allowed action: `znak` „<the target's name>”`opis`, e.g. "Kopiuj do „Obrazy” (import)". */
static const struct regula {
    int zrodlo, cel, dzialanie;
    const char *znak, *tekst, *opis;
} reguly[] = {
    { C1_PZ_FOLDER, C1_PC_FOLDER, C1_PD_PRZENIES, TS("Przenieś do"), NULL, NULL },
    { C1_PZ_FOLDER, C1_PC_KOSZ, C1_PD_KOSZ, TS("Do Kosza"), NULL, NULL },
    { C1_PZ_FOLDER, C1_PC_PENDRIVE, C1_PD_NA_PENDRIVE, TS("Kopiuj na"), NULL, NULL }, /* 0.30.0 (ADR 0116) */
    { C1_PZ_PULPIT, C1_PC_FOLDER, C1_PD_PRZENIES, TS("Przenieś do"), NULL, NULL },
    { C1_PZ_PULPIT, C1_PC_KOSZ, C1_PD_KOSZ, TS("Do Kosza"), NULL, NULL },
    { C1_PZ_PULPIT, C1_PC_PENDRIVE, C1_PD_NA_PENDRIVE, TS("Kopiuj na"), NULL, NULL },
    { C1_PZ_KOSZ, C1_PC_FOLDER, C1_PD_PRZYWROC, TS("Przywróć do"), NULL, NULL },
    { C1_PZ_KOSZ, C1_PC_KOSZ, C1_PD_NIC, NULL, NULL, NULL },
    { C1_PZ_KOSZ, C1_PC_PENDRIVE, C1_PD_ODMOWA, Z_KOSZA, Z_KOSZA_JAK, NULL },
    { C1_PZ_PENDRIVE, C1_PC_FOLDER, C1_PD_IMPORT, TS("Kopiuj do"), NULL, TS(" (import)") },
    { C1_PZ_PENDRIVE, C1_PC_KOSZ, C1_PD_ODMOWA, TS("Kosz jest tylko dla plików w C1"),
      TS("Nie możesz: Kosz trzyma tylko pliki, które są w C1."), TS("Z pendrive'a usuniesz je przyciskiem „Usuń”, od razu na zawsze.") },
    { C1_PZ_PENDRIVE, C1_PC_PENDRIVE, C1_PD_ODMOWA, TS("Na pendrivie nie przeniesiesz"),
      TS("Nie możesz: C1 nie przenosi plików między folderami pendrive'a."), TS("Skopiuj je najpierw do C1.") },
    { C1_PZ_STALY, C1_PC_FOLDER, C1_PD_ODMOWA, TS("Ten folder jest stały"), STALE, NULL },
    { C1_PZ_STALY, C1_PC_KOSZ, C1_PD_ODMOWA, TS("Ten folder jest stały"), STALE, NULL },
    { C1_PZ_STALY, C1_PC_PENDRIVE, C1_PD_NA_PENDRIVE, TS("Kopiuj na"), NULL, NULL }, /* a whole folder of C1, as a copy to keep */
    /* 0.11.0 step 4 (ADR 0052): onto a browser session's window — the session gets a copy, the files stay in Pliki */
    { C1_PZ_FOLDER, C1_PC_STREFA, C1_PD_DO_STREFY, TS("Kopia do sesji"), NULL, NULL },
    { C1_PZ_PULPIT, C1_PC_STREFA, C1_PD_DO_STREFY, TS("Kopia do sesji"), NULL, NULL },
    { C1_PZ_KOSZ, C1_PC_STREFA, C1_PD_ODMOWA, Z_KOSZA, Z_KOSZA_JAK, NULL },
    { C1_PZ_PENDRIVE, C1_PC_STREFA, C1_PD_DO_STREFY, TS("Kopia do sesji"), NULL, NULL }, /* 0.30.0 (ADR 0116) */
    { C1_PZ_STALY, C1_PC_STREFA, C1_PD_ODMOWA, TS("Ten folder jest stały"), STALE, NULL },
    /* 0.30.0: onto the window of an application of C1 that opens files */
    { C1_PZ_FOLDER, C1_PC_APLIKACJA, C1_PD_OTWORZ, TS("Otwórz w oknie"), NULL, NULL },
    { C1_PZ_PULPIT, C1_PC_APLIKACJA, C1_PD_OTWORZ, TS("Otwórz w oknie"), NULL, NULL },
    { C1_PZ_KOSZ, C1_PC_APLIKACJA, C1_PD_ODMOWA, Z_KOSZA, Z_KOSZA_JAK, NULL },
    { C1_PZ_PENDRIVE, C1_PC_APLIKACJA, C1_PD_OTWORZ, TS("Otwórz w oknie"), NULL, NULL },
    { C1_PZ_STALY, C1_PC_APLIKACJA, C1_PD_ODMOWA, TS("Ten folder jest stały"), STALE, NULL },
};

static void odmowa(struct c1_prz_ocena *o, const char *znak, const char *tekst, const char *opis)
{
    o->dzialanie = C1_PD_ODMOWA;
    o->znak = C1_ZN_NIE;
    snprintf(o->znak_tekst, sizeof o->znak_tekst, "%s", znak);
    snprintf(o->tekst, sizeof o->tekst, "%s", tekst);
    snprintf(o->opis, sizeof o->opis, "%s", opis != NULL ? opis : "");
}

/* D8 (owner, 2026-11-12): ask before Kosz for more than one entry or a folder with something inside (the desktop does
 * not see inside folders: it asks for every folder); one file goes without a question — Kosz keeps it 30 days. */
static void pytanie_kosz(const struct c1_prz_co *c, struct c1_prz_ocena *o)
{
    o->pytaj = c->ile > 1 || (c->folderow > 0 && c->w_srodku != 0);
    if (!o->pytaj)
        return;
    if (c->ile > 1) {
        snprintf(o->tekst, sizeof o->tekst, T("Przenieść %d %s do Kosza?"), c->ile, c1_odmiana(c->ile, TS("element"), TS("elementy"), TS("elementów")));
        snprintf(o->opis, sizeof o->opis, T("Kosz usuwa je po %d dniach. Do tego czasu możesz je przywrócić."), C1_KOSZ_DNI);
        return;
    }
    snprintf(o->tekst, sizeof o->tekst, T("Przenieść folder „%s” do Kosza?"), c->nazwa != NULL ? c->nazwa : "");
    if (c->w_srodku > 0)
        snprintf(o->opis, sizeof o->opis, T("W środku: %d %s."), c->w_srodku, c1_odmiana(c->w_srodku, TS("element"), TS("elementy"), TS("elementów")));
    else
        snprintf(o->opis, sizeof o->opis, T("Razem z tym, co jest w środku. Kosz usuwa je po %d dniach."), C1_KOSZ_DNI);
}

/* 0.30.0: an application opens one file, of a type it knows. */
static void ograniczenia_okna(const struct c1_prz_co *c, struct c1_prz_ocena *o)
{
    if (c->folderow > 0)
        odmowa(o, T("Tylko pliki, bez folderów"), T("Nie możesz: w tym oknie otworzysz tylko plik."), NULL);
    else if (c->ile > 1)
        odmowa(o, T("Po jednym pliku"), T("Nie możesz: upuść jeden plik."), NULL);
    else if (!c->otwiera)
        odmowa(o, T("To okno nie otwiera takich plików"), T("Nie możesz: to okno nie otwiera takich plików."), NULL);
}

/* What every allowed action still has to pass: not into itself, not too deep, room for an import or a copy, only files
 * for a copy and a session (0.11.0 step 4). */
static void ograniczenia(const struct c1_prz_co *c, struct c1_prz_ocena *o)
{
    char t[sizeof o->tekst];
    int64_t mb = (int64_t)((c->bajty + (1u << 20) - 1) >> 20);
    if (o->dzialanie == C1_PD_OTWORZ) {
        ograniczenia_okna(c, o);
        return;
    }
    if ((o->dzialanie == C1_PD_KOPIUJ || o->dzialanie == C1_PD_DO_STREFY) && c->folderow > 0) {
        odmowa(o, T("Tylko pliki, bez folderów"), o->dzialanie == C1_PD_KOPIUJ
                   ? T("Nie możesz: kopiować możesz tylko pliki, bez folderów.") : T("Nie możesz: do przeglądarki tylko pliki, bez folderów."), NULL);
    } else if (o->dzialanie == C1_PD_DO_STREFY && c->ile > C1_PRZ_DO_STREFY_MAKS) {
        snprintf(t, sizeof t, T("Nie możesz: najwyżej %d plików naraz."), C1_PRZ_DO_STREFY_MAKS);
        odmowa(o, T("Za dużo plików naraz"), t, NULL);
    } else if (c->w_siebie && (o->dzialanie == C1_PD_PRZENIES || o->dzialanie == C1_PD_PRZYWROC)) {
        odmowa(o, T("Folder nie może trafić do samego siebie"), T("Nie możesz: folder nie może trafić do samego siebie."), NULL);
    } else if (c->za_gleboko && o->dzialanie != C1_PD_KOSZ) {
        snprintf(t, sizeof t, T("Nie możesz: najwyżej %d folderów w folderach."), C1_DOK_GLEBOKOSC);
        odmowa(o, T("Za dużo folderów w folderach"), t, NULL);
    } else if ((o->dzialanie == C1_PD_IMPORT || o->dzialanie == C1_PD_KOPIUJ) && c->wolne_mb >= 0 && mb > c->wolne_mb) {
        snprintf(t, sizeof t, T("Nie możesz: brak miejsca na pliki (zostało %lld MB)."), (long long)c->wolne_mb);
        odmowa(o, T("Brak miejsca na pliki"), t, NULL);
    }
}

void c1_prz_ocen(const struct c1_prz_co *c, struct c1_prz_ocena *o)
{
    const struct regula *r = NULL;
    memset(o, 0, sizeof *o);
    for (size_t i = 0; i < sizeof reguly / sizeof reguly[0]; i++)
        if (reguly[i].zrodlo == c->zrodlo && reguly[i].cel == c->cel)
            r = &reguly[i];
    if (r == NULL || r->dzialanie == C1_PD_NIC || c->ile < 1)
        return;
    if (r->dzialanie == C1_PD_ODMOWA) {
        odmowa(o, c1_t(r->znak), c1_t(r->tekst), c1_t(r->opis));
        return;
    }
    if (r->dzialanie == C1_PD_NA_PENDRIVE && c->tylko_odczyt) {
        odmowa(o, T("Ten pendrive jest tylko do odczytu"), T("Nie możesz: C1 tylko czyta ten pendrive (nie ma on FAT32 ani exFAT)."), NULL);
        return;
    }
    o->dzialanie = r->dzialanie;
    if (o->dzialanie == C1_PD_PRZENIES && c->kopia) /* D6: A — Ctrl: a copy (also into the folder they lie in) */
        o->dzialanie = C1_PD_KOPIUJ;
    else if (c->ten_sam && o->dzialanie != C1_PD_DO_STREFY && o->dzialanie != C1_PD_OTWORZ) { /* the folder they lie in already */
        o->dzialanie = C1_PD_NIC;
        return;
    }
    o->znak = o->dzialanie == C1_PD_PRZENIES || o->dzialanie == C1_PD_KOSZ || o->dzialanie == C1_PD_PRZYWROC ||
              o->dzialanie == C1_PD_OTWORZ ? C1_ZN_PRZENIES : C1_ZN_KOPIUJ;
    if (c->cel_nazwa != NULL)
        snprintf(o->znak_tekst, sizeof o->znak_tekst, "%s „%s”%s", o->dzialanie == C1_PD_KOPIUJ ? T("Kopiuj do") : c1_t(r->znak),
                 c->cel_nazwa, r->opis != NULL ? c1_t(r->opis) : "");
    else
        snprintf(o->znak_tekst, sizeof o->znak_tekst, "%s", c1_t(r->znak));
    if (o->dzialanie == C1_PD_KOSZ)
        pytanie_kosz(c, o);
    ograniczenia(c, o);
    if (o->dzialanie == C1_PD_ODMOWA)
        o->pytaj = 0;
}

const char *c1_prz_powod(int wynik)
{
    switch (wynik) {
    case C1_DOK_BLAD_MIEJSCE: return T("Nie możesz: najwyżej 8 folderów w folderach (albo folderu już nie ma).");
    case C1_DOK_BLAD_ZAJETA: return T("Nie możesz: taka nazwa już jest w tym folderze.");
    case C1_DOK_BLAD_PELNO: return T("Nie możesz: za dużo plików i folderów (C1 mieści 16 384).");
    case C1_DOK_BLAD_BRAK_MIEJSCA:
    case C1_SKARB_PELNY: return T("Nie możesz: brak miejsca na pliki.");
    case C1_DOK_BLAD_BRAK: return T("Nie możesz: tego pliku już tu nie ma.");
    case C1_SKARB_ZLE_HASLO: return T("Nie możesz: dane są zablokowane hasłem.");
    default: return T("Nie udało się.");
    }
}

/* ---- drawing ---- */

#define KARTA_H 38
#define KARTA_SZER_MAKS 240

static int32_t karta_szer(const char *nazwa)
{
    int32_t w = 48 + c1_tekst_szer(C1_CZ_MALA_MOCNA, nazwa);
    return w > KARTA_SZER_MAKS ? KARTA_SZER_MAKS : w;
}

static int32_t znak_szer(const struct c1_prz_ocena *oc)
{
    return oc->znak == C1_ZN_BRAK ? 0 : 36 + c1_tekst_szer(C1_CZ_MALA_MOCNA, oc->znak_tekst);
}

int32_t c1_prz_znak_rysuj(struct c1_obraz *o, int32_t x, int32_t y, const struct c1_prz_ocena *oc)
{
    uint32_t tlo = oc->znak == C1_ZN_KOPIUJ ? ZN_KOPIUJ : oc->znak == C1_ZN_NIE ? ZN_NIE : ZN_PRZENIES;
    int32_t w = znak_szer(oc);
    float cx = (float)x + 14, cy = (float)y + C1_PRZ_ZNAK_WYS / 2.0f;
    if (w == 0)
        return 0;
    c1_cien(o, (float)x, (float)y, (float)w, C1_PRZ_ZNAK_WYS, 12, 2, 6, 60);
    c1_zaokraglony(o, (float)x, (float)y, (float)w, C1_PRZ_ZNAK_WYS, 12, c1_kolor(tlo, 245));
    c1_kolo(o, cx, cy, 8, c1_kolor(0xffffff, 255));
    if (oc->znak == C1_ZN_PRZENIES) { /* → */
        c1_kreska(o, cx - 4, cy, cx + 4, cy, 1.5f, c1_kolor(tlo, 255));
        c1_kreska(o, cx + 1, cy - 3, cx + 4, cy, 1.5f, c1_kolor(tlo, 255));
        c1_kreska(o, cx + 1, cy + 3, cx + 4, cy, 1.5f, c1_kolor(tlo, 255));
    } else if (oc->znak == C1_ZN_KOPIUJ) { /* + */
        c1_kreska(o, cx - 4, cy, cx + 4, cy, 1.75f, c1_kolor(tlo, 255));
        c1_kreska(o, cx, cy - 4, cx, cy + 4, 1.75f, c1_kolor(tlo, 255));
    } else { /* ⦸ */
        c1_okrag(o, cx, cy, 4.5f, 1.5f, c1_kolor(tlo, 255));
        c1_kreska(o, cx - 3, cy + 3, cx + 3, cy - 3, 1.5f, c1_kolor(tlo, 255));
    }
    c1_tekst(o, C1_CZ_MALA_MOCNA, x + 28, y + 17, oc->znak_tekst, c1_kolor(0xffffff, 255), 0);
    return w;
}

void c1_prz_rysuj(struct c1_obraz *o, const struct c1_motyw *mt, int32_t x, int32_t y, enum c1_ikona ik, const char *nazwa,
                  int ile, const struct c1_prz_ocena *oc)
{
    int32_t w = karta_szer(nazwa), kx = x + 12, ky = y + 16;
    char licz[16];
    c1_cien(o, (float)kx, (float)ky, (float)w, KARTA_H, 10, 4, 12, 60);
    c1_zaokraglony(o, (float)kx, (float)ky, (float)w, KARTA_H, 10, c1_kolor(mt->pole, 215)); /* half see-through */
    c1_obrys(o, (float)kx, (float)ky, (float)w, KARTA_H, 10, 1.0f, c1_kolor(mt->tekst, 20));
    c1_zaokraglony(o, (float)kx + 6, (float)ky + 6, 26, 26, 7, c1_kolor(mt->najechanie, 230));
    c1_ikona(o, ik, (float)kx + 10, (float)ky + 10, 18, c1_kolor(mt->tekst2, 255));
    c1_tekst(o, C1_CZ_MALA_MOCNA, kx + 40, ky + 24, nazwa, c1_kolor(mt->tekst, 255), w - 48);
    if (ile > 1) { /* the count in the accent colour on the card's corner */
        int32_t lw;
        snprintf(licz, sizeof licz, "%d", ile);
        lw = c1_tekst_szer(C1_CZ_MALA_MOCNA, licz) + 12;
        lw = lw < 22 ? 22 : lw;
        c1_zaokraglony(o, (float)(kx + w - lw / 2 - 2), (float)ky - 9, (float)lw, 22, 11, c1_kolor(mt->akcent, 255));
        c1_tekst(o, C1_CZ_MALA_MOCNA, kx + w - lw / 2 - 2 + (lw - c1_tekst_szer(C1_CZ_MALA_MOCNA, licz)) / 2, ky + 7, licz,
                 c1_kolor(mt->na_akcencie, 255), 0);
    }
    c1_prz_znak_rysuj(o, kx, ky + KARTA_H + 8, oc);
}
