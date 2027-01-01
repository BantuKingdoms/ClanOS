/* C1 Podgląd — skarbiec (fd 4) and the file to open (fd 5) (0.8.2 step 4, ADR 0037).
 *
 * Podgląd sees only what skarbiec lets it (its row in the table of rights, dok_kanal.c): the pictures of the folders of
 * the files the user opened in it — by a double click in Pliki or on the desktop (DOK_OTWORZ → PLIK_OTWORZ on fd 5), or
 * in the file picker ("Otwórz…": DOK_WYBIERZ → DOK_WYBRANY) — read only, and Kosz for them (D2), until it closes. A
 * picture on a USB stick (0.30.0, ADR 0116: PLIK_PENDRIVE on fd 5) comes from the stick's czytnik the same way, with the
 * pictures of its folder there. Which of the two is read, and that what they send is checked: przybornik c1_zrodlo. Names
 * never reach the log — only positions and counts. Part of Podgląd (podglad.h). */
#include <string.h>
#include <unistd.h>

#include "c1_jezyk.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "c1_uslugi.h"
#include "c1_zrodlo.h"
#include "kolejnosc.h"
#include "podglad.h"

struct c1_dok_wpis wpisy[C1_DOK_MAKS];
int n_wpisow;
int zdjecia[C1_DOK_MAKS], n_zdjec, pozycja = -1;
const char *komunikat;
static uint32_t pokazane, folder; /* the picture shown and its folder (0: none) */
static uint32_t do_otwarcia;      /* a file from nadzorca or the file picker: shown once the list has it */
static int usuwana = -1;          /* the position of the picture sent to Kosz (the next one is shown after it) */

static void jeden(const struct c1_komunikat *k, int fd);
static void inne_zrodlo(int pendrive);
struct c1_zrodlo zrodlo = { .apl = &apl, .kanal_skarbca = KANAL_SKARBIEC, .kanal_pendrive = KANAL_PENDRIVE, .jeden = jeden,
                            .zmiana = inne_zrodlo };

const struct c1_dok_wpis *wpis(uint32_t id)
{
    for (int i = 0; i < n_wpisow; i++)
        if (wpisy[i].id == id)
            return &wpisy[i];
    return NULL;
}

const struct c1_dok_wpis *biezace(void)
{
    return pokazane != 0 ? wpis(pokazane) : NULL;
}

/* The files are read from skarbiec or a USB stick from now on: nothing of the other one is shown. */
static void inne_zrodlo(int pendrive)
{
    n_wpisow = n_zdjec = 0;
    pozycja = usuwana = -1;
    pokazane = folder = 0;
    komunikat = pendrive ? NULL : T("Pendrive odłączony."); /* else the next file goes in its place at once */
    c1_zrodlo_spis(&zrodlo);
}

int z_pendrive(void)
{
    return zrodlo.na_pendrivie;
}

void pokaz(int poz)
{
    const struct c1_dok_wpis *w = poz >= 0 && poz < n_zdjec ? &wpisy[zdjecia[poz]] : NULL;
    pozycja = w != NULL ? poz : -1;
    pokazane = w != NULL ? w->id : 0;
    komunikat = NULL;
    tapeta_stan = NULL;
    if (w == NULL)
        return;
    c1_log(TAG, "zdjęcie %d z %d", poz + 1, n_zdjec); /* the tests follow Podgląd by this line */
    obraz_zadaj(w);
}

/* The pictures of the folder shown, after every list: the one shown stays (decoded again when its content changed), or
 * (gone to Kosz, moved) the next one. */
static void ulozy(void)
{
    int bylo = pozycja;
    n_zdjec = kol_zdjecia(wpisy, n_wpisow, folder, zdjecia);
    pozycja = kol_pozycja(wpisy, zdjecia, n_zdjec, pokazane);
    if (pozycja < 0 && pokazane != 0)
        pokaz(kol_po_usunieciu(usuwana >= 0 ? usuwana : bylo, n_zdjec));
    else if (pozycja >= 0)
        obraz_zadaj(&wpisy[zdjecia[pozycja]]); /* nothing when its content is the same */
    usuwana = -1;
}

/* A file Podgląd was given: shown, with the pictures of its folder around it. */
static void otworz(void)
{
    const struct c1_dok_wpis *w = wpis(do_otwarcia);
    do_otwarcia = 0;
    if (w == NULL || !kol_zdjecie(w)) {
        komunikat = T("Tego pliku nie ma albo nie jest zdjęciem.");
        return;
    }
    folder = w->rodzic;
    n_zdjec = kol_zdjecia(wpisy, n_wpisow, folder, zdjecia);
    pokaz(kol_pozycja(wpisy, zdjecia, n_zdjec, w->id));
}

static void lista_przyszla(const struct c1_komunikat *k, int fd)
{
    static struct c1_dok_wpis nowe[C1_DOK_MAKS];
    int n = c1_zrodlo_lista(&zrodlo, k, fd, nowe, C1_DOK_MAKS);
    if (n < 0)
        return;
    memcpy(wpisy, nowe, (size_t)n * sizeof nowe[0]);
    n_wpisow = n;
    if (do_otwarcia != 0)
        otworz();
    else
        ulozy();
}

static void wynik(const struct c1_komunikat *k)
{
    if (obraz_wynik(k) || k->b == 0)
        return;
    c1_log(TAG, "skarbiec odmówił (komunikat %d, wynik %d)", k->a, k->b);
    if (k->a == C1_KOM_DOK_KOSZ)
        komunikat = T("Nie udało się przenieść zdjęcia do Kosza.");
    else if (k->a == C1_KOM_DOK_WYBIERZ)
        komunikat = k->b == C1_DOK_BLAD_CZEKA ? T("Okno wyboru pliku jest już otwarte dla innej aplikacji.")
                                              : T("Nie można teraz otworzyć okna wyboru pliku.");
    else if (k->a == C1_KOM_DOK_SPIS)
        komunikat = k->b == C1_SKARB_ZLE_HASLO ? T("Dane są zablokowane hasłem.") : T("Nie można odczytać listy zdjęć.");
}

static void jeden(const struct c1_komunikat *k, int fd)
{
    switch (k->typ) {
    case C1_KOM_DOK_LISTA:
        lista_przyszla(k, fd);
        break;
    case C1_KOM_DOK_TRESC:
        obraz_tresc(k, fd);
        break;
    case C1_KOM_DOK_WYNIK:
        wynik(k);
        break;
    case C1_KOM_DOK_ZMIANA:
        c1_zrodlo_spis(&zrodlo);
        break;
    case C1_KOM_DOK_WYBRANY: /* the user picked a picture (0: cancelled) — it is Podgląd's now */
        c1_log(TAG, "okno wyboru pliku: %s", k->obiekt != 0 ? "zdjęcie wybrane" : "anulowano");
        if (k->obiekt != 0) {
            komunikat = NULL;
            do_otwarcia = k->obiekt;
            c1_zrodlo_spis(&zrodlo);
        }
        break;
    default:
        break;
    }
}

static void zrodlo_odbierz(void)
{
    c1_zrodlo_odbierz(&zrodlo);
}

/* fd 5: a file the user opened in Podgląd (skarbiec gave it to us already). */
static void plik_odbierz(void)
{
    for (int n = 0; n < 8; n++) {
        struct c1_komunikat k;
        uint32_t id;
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(FD_PLIK, 0, C1_KIER_OD_NADZORCY, &k, &fd);
        if (w == C1_ODB_PUSTO)
            break;
        if (w == C1_ODB_KONIEC) {
            apl.kanaly[KANAL_PLIK].fd = -1;
            break;
        }
        if (w != C1_ODB_JEST || (id = c1_zrodlo_plik(&zrodlo, &k, fd)) == 0)
            continue;
        komunikat = NULL;
        do_otwarcia = id;
        c1_zrodlo_spis(&zrodlo);
    }
    c1_apl_odswiez(&apl);
}

void do_kosza(void)
{
    const struct c1_dok_wpis *w = biezace();
    if (w == NULL || z_pendrive()) /* a stick is only read here */
        return;
    usuwana = pozycja;
    c1_log(TAG, "do Kosza: zdjęcie %d z %d", pozycja + 1, n_zdjec);
    c1_zrodlo_wyslij(&zrodlo, C1_KOM_DOK_KOSZ, w->id, 0, 0);
}

void wybierz(void)
{
    c1_log(TAG, "Otwórz…: okno wyboru pliku (obrazy)");
    c1_zrodlo_wyslij(&zrodlo, C1_KOM_DOK_WYBIERZ, 0, 0, C1_RODZINA_OBRAZY);
}

void dane_start(void)
{
    apl.kanaly[KANAL_SKARBIEC].dane = apl.kanaly[KANAL_PENDRIVE].dane = zrodlo_odbierz;
    apl.kanaly[KANAL_PLIK].fd = FD_PLIK;
    apl.kanaly[KANAL_PLIK].dane = plik_odbierz;
    if (c1_zrodlo_start(&zrodlo, FD_SKARBIEC) != 0)
        c1_log(TAG, "brak kanału do skarbca — zdjęcia niedostępne");
    else
        c1_zrodlo_spis(&zrodlo);
}
