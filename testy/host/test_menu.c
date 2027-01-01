/* Host tests of the menu under the right mouse button (0.8.2 step 5, src/przybornik/c1_menu.c): the rows of a file's
 * menu for every type and place, "Otwórz za pomocą" and "Wyślij do" with the programs of the zones (0.28.5), the message for a file nothing opens, the layout and
 * hit testing, drawing at the edges of an image, and wrapping text (0.10.7 step 3: c1_zawin, also Pliki's details).
 * ASan/UBSan build. */
#include <stdlib.h>
#include <string.h>

#include "c1_dokument.h"
#include "c1_menu.h"
#include "c1_test_host.h"
#include "c1_uslugi.h"

/* The row with action `a` (first), or -1. */
static int wiersz(const struct c1_menu *m, int a)
{
    for (int i = 0; i < m->n; i++)
        if (m->p[i].styl == C1_MS_WIERSZ && m->p[i].akcja == a)
            return i;
    return -1;
}

static int czynne(const struct c1_menu *m, int a)
{
    int i = wiersz(m, a);
    return i >= 0 && !m->p[i].wyszarzona;
}

/* The zones that take files (0.28.5): a C1 without anything from the Sklep, and with Discord and LibreOffice. */
#define Z(s) (1u << (C1_STREFA_##s - 1))
#define SESJE (Z(OGOLNA) | Z(BANK) | Z(PRYWATNA))
#define WSZYSTKIE (SESJE | Z(DISCORD) | Z(LIBREOFFICE))
#define PROGRAM(s) (C1_PROGRAM_STREFY + C1_STREFA_##s)

/* Every type in Pliki and on the desktop: what the menu offers follows C1_OTWIERANIE and C1_OTWIERANIE_STREF. */
static void typy(uint32_t strefy)
{
    struct c1_menu m;
    for (int typ = 1; typ <= C1_TYPY_MAKS; typ++) {
        int a[C1_PROGRAMOW_MAKS], ma = c1_dok_programy(typ, strefy, a) > 0;
        for (int gdzie = C1_MM_PLIKI; gdzie <= C1_MM_PULPIT; gdzie++) {
            c1_menu_pliku(&m, (enum c1_menu_miejsce)gdzie, 0, typ, strefy);
            EXPECT(wiersz(&m, C1_MA_OTWORZ) == 0 && m.p[0].mocna);
            EXPECT(czynne(&m, C1_MA_OTWORZ) == ma && czynne(&m, C1_MA_ZA_POMOCA)); /* 0.11.0: the sessions open any type */
            EXPECT(czynne(&m, C1_MA_WYSLIJ_DO) && m.p[wiersz(&m, C1_MA_WYSLIJ_DO)].podmenu);
            EXPECT(wiersz(&m, C1_MA_ZA_POMOCA) == 1 && m.p[1].podmenu);
            EXPECT(ma || strstr(m.p[0].podpowiedz, c1_dok_ze_sklepu(typ) != 0 ? "LibreOffice. Znajdziesz go w Sklepie"
                                                                             : "nie ma jeszcze aplikacji") != NULL);
            EXPECT(czynne(&m, C1_MA_NAZWA) && czynne(&m, C1_MA_USUN));
            EXPECT((wiersz(&m, C1_MA_POKAZ) >= 0) == (gdzie == C1_MM_PULPIT));
            EXPECT(wiersz(&m, C1_MA_PRZYWROC) < 0 && wiersz(&m, C1_MA_IMPORTUJ) < 0);
        }
    }
}

static void t_typy(void)
{
    struct c1_menu m;
    typy(0);
    typy(SESJE);
    typy(WSZYSTKIE);
    /* today: text — Notatki, pictures — Podgląd, PDF — the browser, .docx — LibreOffice once installed; ZIP — nothing */
    c1_menu_pliku(&m, C1_MM_PLIKI, 0, C1_TYP_TEKST, SESJE);
    EXPECT(czynne(&m, C1_MA_OTWORZ));
    c1_menu_pliku(&m, C1_MM_PLIKI, 0, C1_TYP_WEBP, SESJE);
    EXPECT(czynne(&m, C1_MA_OTWORZ));
    c1_menu_pliku(&m, C1_MM_PLIKI, 0, C1_TYP_PDF, SESJE);
    EXPECT(czynne(&m, C1_MA_OTWORZ));
    c1_menu_pliku(&m, C1_MM_PLIKI, 0, C1_TYP_DOCX, SESJE);
    EXPECT(!czynne(&m, C1_MA_OTWORZ));
    c1_menu_pliku(&m, C1_MM_PLIKI, 0, C1_TYP_DOCX, WSZYSTKIE);
    EXPECT(czynne(&m, C1_MA_OTWORZ));
    c1_menu_pliku(&m, C1_MM_PULPIT, 0, C1_TYP_ZIP, WSZYSTKIE);
    EXPECT(!czynne(&m, C1_MA_OTWORZ) && czynne(&m, C1_MA_ZA_POMOCA) && czynne(&m, C1_MA_POKAZ));
}

static void t_miejsca(void)
{
    struct c1_menu m;
    /* many selected (0.8.2 step 6): only what can be done to all of them */
    c1_menu_wielu(&m, C1_MM_PLIKI, 12);
    EXPECT(strcmp(m.p[0].tekst, "Zaznaczone: 12") == 0 && m.p[0].styl == C1_MS_TEKST && czynne(&m, C1_MA_USUN) &&
           wiersz(&m, C1_MA_OTWORZ) < 0 && wiersz(&m, C1_MA_NAZWA) < 0);
    c1_menu_wielu(&m, C1_MM_PLIKI, C1_MENU_OTWORZ_NARAZ);
    EXPECT(czynne(&m, C1_MA_OTWORZ) && czynne(&m, C1_MA_USUN));
    c1_menu_wielu(&m, C1_MM_KOSZ, 2);
    EXPECT(czynne(&m, C1_MA_PRZYWROC) && czynne(&m, C1_MA_NA_ZAWSZE) && wiersz(&m, C1_MA_USUN) < 0);
    c1_menu_wielu(&m, C1_MM_PENDRIVE, 3);
    EXPECT(czynne(&m, C1_MA_IMPORTUJ) && czynne(&m, C1_MA_OTWORZ) && m.n == 4);
    c1_menu_pliku(&m, C1_MM_PLIKI, 1, 0, SESJE); /* a folder: into it, no applications */
    EXPECT(czynne(&m, C1_MA_OTWORZ) && wiersz(&m, C1_MA_ZA_POMOCA) < 0 && czynne(&m, C1_MA_NAZWA) && czynne(&m, C1_MA_USUN));
    EXPECT(wiersz(&m, C1_MA_WYSLIJ_DO) < 0); /* a folder does not go to a session */
    c1_menu_pliku(&m, C1_MM_PULPIT, 1, 0, SESJE);
    EXPECT(wiersz(&m, C1_MA_POKAZ) >= 0 && wiersz(&m, C1_MA_ZA_POMOCA) < 0);
    c1_menu_pliku(&m, C1_MM_KOSZ, 0, C1_TYP_TEKST, SESJE); /* Kosz: back, or for good */
    EXPECT(m.n == 3 && czynne(&m, C1_MA_PRZYWROC) && czynne(&m, C1_MA_NA_ZAWSZE) && m.p[2].akcent);
    EXPECT(wiersz(&m, C1_MA_OTWORZ) < 0 && wiersz(&m, C1_MA_USUN) < 0 && wiersz(&m, C1_MA_NAZWA) < 0);
    c1_menu_pliku(&m, C1_MM_PENDRIVE, 0, C1_TYP_JPEG, SESJE); /* a stick: opened there (0.30.0), or taken over */
    EXPECT(czynne(&m, C1_MA_OTWORZ) && czynne(&m, C1_MA_ZA_POMOCA) && czynne(&m, C1_MA_WYSLIJ_DO) && czynne(&m, C1_MA_IMPORTUJ));
    EXPECT(wiersz(&m, C1_MA_NAZWA) < 0 && wiersz(&m, C1_MA_USUN) < 0);
    c1_menu_pliku(&m, C1_MM_PENDRIVE, 1, 0, SESJE);
    EXPECT(m.n == 1 && czynne(&m, C1_MA_OTWORZ));
}

/* 0.30.0 (ADR 0116): a stick C1 writes on, and copies onto it from the menu of C1's own files. */
static void t_pendrive_zapis(void)
{
    struct c1_menu m;
    char opis[400];
    for (int folder = 0; folder <= 1; folder++) { /* no Kosz there: "Usuń na zawsze" */
        c1_menu_pliku(&m, C1_MM_PENDRIVE_ZAPIS, folder, folder ? 0 : C1_TYP_JPEG, SESJE);
        EXPECT(czynne(&m, C1_MA_NAZWA) && czynne(&m, C1_MA_NA_ZAWSZE) && wiersz(&m, C1_MA_USUN) < 0 &&
               (wiersz(&m, C1_MA_IMPORTUJ) >= 0) == !folder);
    }
    c1_menu_wielu(&m, C1_MM_PENDRIVE_ZAPIS, 20);
    EXPECT(czynne(&m, C1_MA_IMPORTUJ) && czynne(&m, C1_MA_NA_ZAWSZE) && wiersz(&m, C1_MA_OTWORZ) < 0);
    c1_menu_pliku(&m, C1_MM_PLIKI, 0, C1_TYP_JPEG, SESJE);
    c1_menu_na_pendrive(&m, 1, "KINGSTON");
    c1_menu_na_pendrive(&m, 3, "Łódź 2026");
    EXPECT(m.n == 8 && wiersz(&m, C1_MA_NA_PENDRIVE) == wiersz(&m, C1_MA_WYSLIJ_DO) + 1 && m.p[3].arg == 1 && m.p[4].arg == 3 &&
           m.p[5].styl == C1_MS_KRESKA && m.p[6].akcja == C1_MA_NAZWA && strcmp(m.p[3].tekst, "Kopiuj na „KINGSTON”") == 0);
    c1_menu_opis(&m, 0, 0, opis, sizeof opis); /* a label is the user's text: never in the log */
    EXPECT(strstr(opis, "KINGSTON") == NULL && strstr(opis, "Kopiuj na Pendrive 1 ") != NULL && strstr(opis, "Kopiuj na Pendrive 3 ") != NULL);
    c1_menu_wielu(&m, C1_MM_PLIKI, 20); /* only "Usuń" under the title: the copies come under the hairline */
    c1_menu_na_pendrive(&m, 1, "A");
    c1_menu_na_pendrive(&m, 2, "B");
    EXPECT(m.n == 5 && m.p[1].styl == C1_MS_KRESKA && m.p[2].arg == 1 && m.p[3].arg == 2 && m.p[4].akcja == C1_MA_USUN);
    while (m.n < C1_MENU_MAKS)
        c1_menu_dodaj(&m, "x", C1_MA_USUN, 0);
    c1_menu_na_pendrive(&m, 4, "C"); /* a full menu stays as it is */
    EXPECT(m.n == C1_MENU_MAKS && m.p[2].arg == 1 && m.p[4].akcja == C1_MA_USUN);
}

/* What a double click opens a type with: the one chosen, else the first that can be offered now. */
static void t_czym_otworzyc(void)
{
    /* Pliki was "none chosen" (0.8.0–0.8.2) */
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_TEKST, C1_APL_NOTATKI, SESJE) == C1_APL_NOTATKI);
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_TEKST, C1_APL_PLIKI, SESJE) == C1_APL_NOTATKI);
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_JPEG, C1_APL_PLIKI, SESJE) == C1_APL_PODGLAD);
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_JPEG, C1_APL_NOTATKI, SESJE) == C1_APL_PODGLAD); /* Notatki opens no pictures */
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_ZIP, C1_APL_PLIKI, WSZYSTKIE) == 0 && c1_dok_czym_otworzyc(C1_TYP_INNY, 0, WSZYSTKIE) == 0);
    EXPECT(c1_dok_czym_otworzyc(0, C1_APL_NOTATKI, SESJE) == 0 &&
           c1_dok_czym_otworzyc(C1_TYPY_MAKS + 1, C1_APL_PLIKI, SESJE) == 0);
    /* 0.28.5 (ADR 0104): the programs of the zones — a chosen one that is not installed any more falls back */
    EXPECT(c1_dok_domyslna(C1_TYP_PDF) == PROGRAM(OGOLNA) && c1_dok_domyslna(C1_TYP_XLSX) == PROGRAM(LIBREOFFICE) &&
           c1_dok_domyslna(C1_TYP_TEKST) == C1_APL_NOTATKI && c1_dok_domyslna(C1_TYP_ARCHIWUM) == C1_APL_PLIKI);
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_PDF, C1_APL_PLIKI, SESJE) == PROGRAM(OGOLNA));
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_PDF, PROGRAM(BANK), SESJE) == PROGRAM(BANK));
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_ODT, PROGRAM(LIBREOFFICE), SESJE) == 0);
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_ODT, PROGRAM(LIBREOFFICE), WSZYSTKIE) == PROGRAM(LIBREOFFICE));
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_TEKST, PROGRAM(LIBREOFFICE), WSZYSTKIE) == PROGRAM(LIBREOFFICE));
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_TEKST, PROGRAM(LIBREOFFICE), SESJE) == C1_APL_NOTATKI);
    EXPECT(c1_dok_ze_sklepu(C1_TYP_ODT) == C1_STREFA_LIBREOFFICE && c1_dok_ze_sklepu(C1_TYP_ZIP) == 0);
    /* 0.28.7: LibreOffice opens what it reads, after the program that shows it best */
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_PDF, C1_APL_PLIKI, WSZYSTKIE) == PROGRAM(OGOLNA) &&
           c1_dok_czym_otworzyc(C1_TYP_PDF, PROGRAM(LIBREOFFICE), WSZYSTKIE) == PROGRAM(LIBREOFFICE) &&
           c1_dok_czym_otworzyc(C1_TYP_PDF, PROGRAM(LIBREOFFICE), SESJE) == PROGRAM(OGOLNA)); /* chosen, not installed yet */
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_PNG, C1_APL_PLIKI, WSZYSTKIE) == C1_APL_PODGLAD &&
           c1_dok_czym_otworzyc(C1_TYP_PNG, PROGRAM(LIBREOFFICE), WSZYSTKIE) == PROGRAM(LIBREOFFICE));
    EXPECT(c1_dok_czym_otworzyc(C1_TYP_CSV, C1_APL_PLIKI, WSZYSTKIE) == PROGRAM(LIBREOFFICE) &&
           c1_dok_czym_otworzyc(C1_TYP_CSV, C1_APL_PLIKI, SESJE) == C1_APL_NOTATKI &&
           c1_dok_czym_otworzyc(C1_TYP_HTML, C1_APL_PLIKI, SESJE) == PROGRAM(OGOLNA));
    /* a number is one program: an application, or a zone that opens the type */
    EXPECT(c1_program_strefy(PROGRAM(DISCORD)) == C1_STREFA_DISCORD && c1_program_strefy(C1_APL_NOTATKI) == 0 &&
           c1_program_strefy(C1_PROGRAM_STREFY) == 0 && c1_program_strefy(C1_PROGRAM_STREFY + C1_STREFY_MAKS + 1) == 0);
    EXPECT(!c1_dok_otwiera(PROGRAM(DISCORD), C1_TYP_PNG) && !c1_dok_otwiera(PROGRAM(LIBREOFFICE), C1_TYP_MP3) &&
           !c1_dok_otwiera(PROGRAM(OGOLNA), C1_TYP_TIFF));
}

/* The names of the programs as the user sees them. */
static void t_nazwy(void)
{
    char t[64];
    EXPECT(strcmp(c1_program_nazwa(C1_APL_NOTATKI, t, sizeof t), "Notatki") == 0);
    EXPECT(strcmp(c1_program_nazwa(PROGRAM(LIBREOFFICE), t, sizeof t), "LibreOffice") == 0);
    EXPECT(strcmp(c1_program_nazwa(PROGRAM(BANK), t, sizeof t), "Przeglądarka · Bank") == 0);
}

static void t_za_pomoca(void)
{
    struct c1_menu m;
    int a[2] = { C1_APL_PODGLAD, C1_APL_NOTATKI };
    c1_menu_za_pomoca(&m, C1_TYP_TEKST, C1_APL_PLIKI, SESJE, 0); /* Notatki, a hairline, the three sessions (0.11.0 step 3) */
    EXPECT(m.n == 5 && m.p[0].akcja == C1_MA_APLIKACJA && m.p[0].arg == C1_APL_NOTATKI && m.p[0].zaznaczona);
    EXPECT(strcmp(m.p[0].tekst, "Notatki") == 0 && wiersz(&m, C1_MA_ZAWSZE) < 0 && m.p[1].styl == C1_MS_KRESKA);
    EXPECT(m.p[2].akcja == C1_MA_W_SESJI && m.p[2].arg == C1_STREFA_OGOLNA && strcmp(m.p[2].tekst, "Przeglądarka · Ogólna") == 0);
    EXPECT(m.p[3].arg == C1_STREFA_BANK && m.p[4].arg == C1_STREFA_PRYWATNA && czynne(&m, C1_MA_W_SESJI));
    c1_menu_za_pomoca(&m, C1_TYP_PNG, C1_APL_PODGLAD, SESJE, 0);
    EXPECT(m.n == 5 && m.p[0].arg == C1_APL_PODGLAD && strcmp(m.p[0].tekst, "Podgląd") == 0);
    /* 0.28.5: LibreOffice installed — a second program for text, "Zawsze otwieraj", then the sessions; all fit the menu */
    c1_menu_za_pomoca(&m, C1_TYP_TEKST, PROGRAM(LIBREOFFICE), WSZYSTKIE, 0);
    EXPECT(m.n == 8 && m.p[1].arg == PROGRAM(LIBREOFFICE) && m.p[1].zaznaczona && !m.p[0].zaznaczona &&
           m.p[3].akcja == C1_MA_ZAWSZE && m.p[4].styl == C1_MS_KRESKA && m.p[7].arg == C1_STREFA_PRYWATNA);
    EXPECT(c1_menu_wys(&m) <= C1_MENU_WYS_MAKS);
    c1_menu_za_pomoca(&m, C1_TYP_PDF, C1_APL_PLIKI, WSZYSTKIE, 0); /* the sessions are its programs: not listed again */
    EXPECT(m.n == 6 && m.p[0].akcja == C1_MA_APLIKACJA && m.p[0].arg == PROGRAM(OGOLNA) && m.p[0].zaznaczona &&
           m.p[3].arg == PROGRAM(LIBREOFFICE) && m.p[5].akcja == C1_MA_ZAWSZE && wiersz(&m, C1_MA_W_SESJI) < 0);
    c1_menu_za_pomoca(&m, C1_TYP_ZIP, C1_APL_PLIKI, WSZYSTKIE, 0); /* nothing opens it: the sessions of the browser only */
    EXPECT(m.n == 3 && m.p[0].akcja == C1_MA_W_SESJI);
    c1_menu_podmenu(&m, C1_MA_WYSLIJ_DO, C1_TYP_PDF, C1_APL_PLIKI, SESJE, 0); /* "Wyślij do": not the test zone */
    EXPECT(m.n == 3 && m.p[0].akcja == C1_MA_DO_SESJI && m.p[0].arg == C1_STREFA_OGOLNA && wiersz(&m, C1_MA_APLIKACJA) < 0);
    c1_menu_podmenu(&m, C1_MA_WYSLIJ_DO, C1_TYP_ZIP, C1_APL_PLIKI, WSZYSTKIE, 0); /* and the installed applications */
    EXPECT(m.n == 5 && m.p[3].arg == C1_STREFA_DISCORD && strcmp(m.p[3].tekst, "Discord") == 0 &&
           m.p[4].arg == C1_STREFA_LIBREOFFICE && strcmp(m.p[4].tekst, "LibreOffice") == 0);
    for (int i = 0; i < m.n; i++)
        EXPECT(m.p[i].arg != C1_STREFA_PROBNA && m.p[i].arg != C1_STREFA_POBIERANIE);
    for (int t = 1; t <= C1_TYPY_MAKS; t++) { /* never Pliki itself */
        c1_menu_za_pomoca(&m, t, C1_APL_PLIKI, WSZYSTKIE, 0);
        for (int i = 0; i < m.n; i++)
            EXPECT(m.p[i].akcja != C1_MA_APLIKACJA || m.p[i].arg != C1_APL_PLIKI);
    }
    /* two programs: both, the one used now marked, then "Zawsze otwieraj tą aplikacją" */
    c1_menu_programow(&m, a, 2, C1_APL_NOTATKI, 1);
    EXPECT(m.n == 4 && !m.p[0].zaznaczona && m.p[1].zaznaczona && m.p[2].styl == C1_MS_KRESKA);
    EXPECT(m.p[3].akcja == C1_MA_ZAWSZE && m.p[3].zaznaczona && czynne(&m, C1_MA_ZAWSZE));
    c1_menu_programow(&m, a, 2, C1_APL_PODGLAD, 0);
    EXPECT(m.p[0].zaznaczona && !m.p[3].zaznaczona);
}

/* "Zawsze otwieraj": the type and the others of its family the program opens. */
static void t_zawsze(void)
{
    struct c1_komunikat u[C1_TYPY_MAKS];
    int n = c1_menu_zawsze(C1_TYP_PDF, PROGRAM(BANK), u);
    EXPECT(n == 1 && u[0].typ == C1_KOM_USTAW && u[0].a == C1_UST_OTWIERANIE + C1_TYP_PDF - 1 && u[0].b == PROGRAM(BANK));
    n = c1_menu_zawsze(C1_TYP_DOCX, PROGRAM(LIBREOFFICE), u);
    EXPECT(n == 5); /* ODT, DOCX, DOC, RTF, the other documents — not text, not the sheets */
    for (int i = 0; i < n; i++)
        EXPECT(c1_ustawienie_poprawne(u[i].a, u[i].b) && c1_typ_rodzina(u[i].a - C1_UST_OTWIERANIE + 1) == c1_typ_rodzina(C1_TYP_DOCX));
    n = c1_menu_zawsze(C1_TYP_PNG, PROGRAM(LIBREOFFICE), u);
    EXPECT(n == 5); /* 0.28.7: the pictures, every one of them */
    EXPECT(c1_menu_zawsze(C1_TYP_MP3, PROGRAM(LIBREOFFICE), u) == 0);
}

static void t_bez_aplikacji(void)
{
    struct c1_menu m, n;
    c1_menu_bez_aplikacji(&m, C1_TYP_ODT, 1); /* 0.28.5: the program waits in the Sklep */
    EXPECT(strcmp(m.p[1].tekst, "Ten plik otwiera LibreOffice. Znajdziesz go w Sklepie.") == 0 && czynne(&m, C1_MA_POKAZ));
    c1_menu_bez_aplikacji(&m, C1_TYP_INNY, 1);
    EXPECT(m.p[0].styl == C1_MS_TEKST && strcmp(m.p[0].tekst, "Plik") == 0);
    EXPECT(strcmp(m.p[1].tekst, C1_MENU_BEZ_APLIKACJI) == 0); /* whole, not cut by the row's buffer */
    EXPECT(czynne(&m, C1_MA_POKAZ) && c1_menu_pod(&m, 40, c1_menu_y(&m, 0) + 10) < 0);
    c1_menu_bez_aplikacji(&n, C1_TYP_ZIP, 0);
    EXPECT(n.n == 2 && wiersz(&n, C1_MA_POKAZ) < 0);
    /* the sentence takes several lines: the panel is higher than with a row of text */
    EXPECT(c1_menu_y(&m, 2) - c1_menu_y(&m, 1) >= 3 * C1_MENU_LINIA);
    EXPECT(c1_menu_wys(&m) <= C1_MENU_WYS_MAKS);
}

/* The centre of every row to click hits that row, in every menu (the rows below a hairline, too). */
static void t_trafienie(void)
{
    struct c1_menu m;
    int a[2] = { C1_APL_PODGLAD, C1_APL_NOTATKI };
    for (int gdzie = C1_MM_PLIKI; gdzie <= C1_MM_PENDRIVE_ZAPIS; gdzie++)
        for (int folder = 0; folder <= 1; folder++)
            for (int typ = folder ? 0 : 1; typ <= (folder ? 0 : C1_TYPY_MAKS); typ++) {
                int czynnych = 0;
                c1_menu_pliku(&m, (enum c1_menu_miejsce)gdzie, folder, typ, SESJE);
                for (int i = 0; i < m.n; i++) {
                    int czynny = m.p[i].styl == C1_MS_WIERSZ && !m.p[i].wyszarzona;
                    int32_t y = c1_menu_y(&m, i) + (m.p[i].styl == C1_MS_WIERSZ ? C1_MENU_WIERSZ / 2 - 2 : 4); /* as c1_menu_opis */
                    czynnych += czynny;
                    EXPECT(c1_menu_pod(&m, m.szer / 2, y) == (czynny ? i : -1));
                }
                EXPECT(czynnych >= 1);
            }
    c1_menu_programow(&m, a, 2, C1_APL_PODGLAD, 0); /* "Zawsze otwieraj" below its hairline */
    EXPECT(c1_menu_pod(&m, 40, c1_menu_y(&m, 3) + C1_MENU_WIERSZ / 2 - 2) == 3);
    c1_menu_bez_aplikacji(&m, C1_TYP_ZIP, 1); /* "Pokaż w Plikach" below the text and its hairline */
    EXPECT(c1_menu_pod(&m, 40, c1_menu_y(&m, 3) + C1_MENU_WIERSZ / 2 - 2) == 3);
    EXPECT(c1_menu_pod(&m, 40, c1_menu_y(&m, 1) + 30) == -1);
}

static void t_uklad(void)
{
    struct c1_menu m, p;
    int32_t x, y, px, py;
    char opis[400];
    c1_menu_pliku(&m, C1_MM_PULPIT, 0, C1_TYP_TEKST, SESJE);
    EXPECT(c1_menu_wys(&m) == 6 + 6 * C1_MENU_WIERSZ + C1_MENU_KRESKA + 6 && c1_menu_wys(&m) <= C1_MENU_WYS_MAKS); /* + Wyślij do */
    /* rows: the one under a point; not the hairline */
    EXPECT(c1_menu_pod(&m, 50, c1_menu_y(&m, 0) + 2) == 0 && c1_menu_pod(&m, 50, c1_menu_y(&m, 2) + 10) == 2);
    EXPECT(c1_menu_pod(&m, 50, c1_menu_y(&m, 4) + 2) == -1 && c1_menu_pod(&m, 2, c1_menu_y(&m, 0) + 2) == -1);
    EXPECT(c1_menu_pod(&m, C1_MENU_SZER - 3, c1_menu_y(&m, 0) + 2) == -1 && c1_menu_pod(&m, 50, -5) == -1);
    c1_menu_opis(&m, 100, 200, opis, sizeof opis);
    EXPECT(strncmp(opis, "Otwórz 216,", 12) == 0 && strstr(opis, "; Usuń 216,") != NULL && strstr(opis, "Pokaż w Plikach") != NULL);
    c1_menu_pliku(&m, C1_MM_PLIKI, 0, C1_TYP_ZIP, SESJE); /* muted rows are not clicked and not logged */
    EXPECT(c1_menu_pod(&m, 50, c1_menu_y(&m, 0) + 2) == -1 && c1_menu_pod(&m, 50, c1_menu_y(&m, 1) + 2) == 1);
    c1_menu_opis(&m, 0, 0, opis, sizeof opis);
    EXPECT(strncmp(opis, "Otwórz za pomocą ", 18) == 0 && strstr(opis, "Otwórz ") == opis && strstr(opis, "Wyślij do ") != NULL);
    c1_menu_opis(&m, 0, 0, opis, 8); /* too small: cut at a whole row (here none) */
    EXPECT(opis[0] == '\0');
    /* at the pointer; to the left of it / above it near the edges */
    c1_menu_polozenie(&m, 300, 100, 920, 560, &x, &y);
    EXPECT(x == 300 && y == 100);
    c1_menu_polozenie(&m, 900, 550, 920, 560, &x, &y);
    EXPECT(x == 900 - C1_MENU_SZER && y == 550 - c1_menu_wys(&m));
    c1_menu_polozenie(&m, 5, 5, 100, 100, &x, &y); /* an area smaller than the menu: never above or left of it */
    EXPECT(x >= 8 - C1_MENU_SZER && y >= 8);
    /* the submenu beside the row, on the left when the right has no room */
    c1_menu_pliku(&m, C1_MM_PLIKI, 0, C1_TYP_TEKST, SESJE);
    c1_menu_za_pomoca(&p, C1_TYP_TEKST, 0, SESJE, 0);
    c1_menu_podmenu_polozenie(&m, 1, &p, 300, 100, 1280, 800, &px, &py);
    EXPECT(px == 300 + C1_MENU_SZER - 4 && py == 100 + c1_menu_y(&m, 1) - 6);
    c1_menu_podmenu_polozenie(&m, 1, &p, 1280 - C1_MENU_SZER - 8, 100, 1280, 800, &px, &py);
    EXPECT(px + C1_MENU_SZER_POD <= 1280 - C1_MENU_SZER - 8 + 4);
    c1_menu_podmenu_polozenie(&m, 1, &p, 300, 790, 1280, 800, &px, &py);
    EXPECT(py + c1_menu_wys(&p) <= 800 - 8);
}

static void t_rysowanie(void)
{
    struct c1_obraz o = { calloc(300 * 200, 4), 300, 200, 300 };
    struct c1_menu m, p;
    int i, rysowane = 0;
    EXPECT(o.px != NULL);
    if (o.px == NULL)
        return;
    c1_menu_pliku(&m, C1_MM_PULPIT, 0, C1_TYP_PDF, SESJE);
    c1_menu_bez_aplikacji(&p, C1_TYP_PDF, 1);
    for (int ciemny = 0; ciemny <= 1; ciemny++) { /* partly outside the image on every side: clipped, no ASan error */
        c1_menu_rysuj(&o, c1_motyw(ciemny), &m, -100, -50, 0);
        c1_menu_rysuj(&o, c1_motyw(ciemny), &m, 200, 120, 4);
        c1_menu_rysuj(&o, c1_motyw(ciemny), &p, 10, 10, -1);
    }
    for (i = 0; i < 300 * 200; i++)
        rysowane += o.px[i] != 0;
    EXPECT(rysowane > 300 * 200 / 4);
    free(o.px);
}

/* Every line c1_zawin gives fits the width; what it gives, joined again, is the text (without the spaces it broke at). */
struct linie {
    char razem[256];
    int za_szeroka;
};

static void linia_testu(const char *t, int nr, void *k)
{
    struct linie *l = k;
    (void)nr;
    l->za_szeroka |= c1_tekst_szer(C1_CZ_MALA, t) > 100;
    strncat(l->razem, t, sizeof l->razem - strlen(l->razem) - 1);
}

static void t_zawijanie(void)
{
    struct linie l = { "", 0 };
    EXPECT(c1_zawin("Folder", 100, C1_CZ_MALA, NULL, NULL) == 1);
    EXPECT(c1_zawin("", 100, C1_CZ_MALA, NULL, NULL) == 0);
    EXPECT(c1_zawin("raz dwa trzy cztery pięć sześć siedem", 100, C1_CZ_MALA, NULL, NULL) >= 3);
    /* one word much longer than the line, Polish letters in it: broken between characters, never cut */
    const char *dlugie = "Sprawozdanie_końcowe_źdźbło_żółć_2026_wersja_ostateczna.txt";
    int n = c1_zawin(dlugie, 100, C1_CZ_MALA, linia_testu, &l);
    EXPECT(n >= 3);
    EXPECT(!l.za_szeroka);
    EXPECT(strcmp(l.razem, dlugie) == 0);
    l = (struct linie){ "", 0 };
    EXPECT(c1_zawin("Usunięcie na zawsze za 30 dni", 100, C1_CZ_MALA, linia_testu, &l) == 2 && !l.za_szeroka);
}

int main(void)
{
    t_zawijanie();
    t_typy();
    t_miejsca();
    t_pendrive_zapis();
    t_czym_otworzyc();
    t_nazwy();
    t_za_pomoca();
    t_zawsze();
    t_bez_aplikacji();
    t_trafienie();
    t_uklad();
    t_rysowanie();
    return C1_TEST_KONIEC("test_menu");
}
