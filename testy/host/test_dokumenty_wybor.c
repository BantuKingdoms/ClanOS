/* C1 — host test of the user's files: the file picker for a program in a zone, and one whose asker is gone (dostep.c,
 * ADR 0104, 0105) (test_dokumenty.h). */
#define C1_TEST_CZESC
#include "test_dokumenty.h"

/* "Zapisz jako" of a program in a zone (ADR 0105): the picker (kw) is open; the shell asks for a place, the user picks a
 * folder and a name — nadzorca hears it; the name of a file there needs the user's "Zastąp". */
static void test_zapis_strefy(int *kn, int *kw, uint32_t plik)
{
    const int32_t z = C1_STREFA_OGOLNA;
    const struct c1_dok_wpis *w = dok_wpis(plik);
    uint32_t folder = w->rodzic;
    char nazwa[C1_DOK_NAZWA] = { 0 };
    struct c1_odebrane od;
    struct c1_komunikat k;
    int fd, n = c1_memfd_z_danymi("t", "Raport.odt", 10), zla = c1_memfd_z_danymi("t", "a/b", 3);
    int tam = c1_memfd_z_danymi("t", w->nazwa, strlen(w->nazwa));
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 3, 0), dup(zla), &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == C1_DOK_BLAD_NAZWA); /* not a name of C1 */
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 10, 0), dup(n), &fd);
    EXPECT(k.typ == 0);
    EXPECT(c1_kanal_odbierz(kw[0], &od) == C1_KANAL_KOMUNIKAT &&
           c1_komunikat_sprawdz(od.dane, od.dlugosc, C1_KIER_OD_SKARBCA, &k) == 0 && k.typ == C1_KOM_DOK_PROSBA && k.d == z &&
           k.e == 10 && od.fd >= 0 && c1_memfd_czytaj(od.fd, nazwa, 10) == 0 && strcmp(nazwa, "Raport.odt") == 0);
    close(od.fd);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, plik, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK); /* a file to open: not what was asked */
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, plik, 10, 0, 0, 0, 0), dup(n), &fd);
    EXPECT(k.b == C1_DOK_BLAD_MIEJSCE); /* not a folder */
    memset(&do_nadz, 0, sizeof do_nadz);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, folder, (int32_t)strlen(w->nazwa), 0, 0, 0, 0), dup(tam), &fd);
    EXPECT(k.b == C1_DOK_BLAD_ZAJETA && do_nadz.typ == 0); /* "Zastąpić?" first */
    EXPECT(!dostep_folder(C1_WL_DO_STREF, C1_FOLDER_WIDEO));
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, C1_FOLDER_WIDEO, 10, 0, 0, 0, 0), dup(n), &fd);
    EXPECT(k.b == 0 && do_nadz.typ == C1_KOM_SKARB_ZAPIS_STREFY && do_nadz.obiekt == C1_FOLDER_WIDEO && do_nadz.a == z &&
           do_nadz.b == 10 && dostep_folder(C1_WL_DO_STREF, C1_FOLDER_WIDEO));
    k = odbierz(kn);
    EXPECT(k.typ == C1_KOM_DOK_WYBRANY && k.obiekt == 0 && k.a == 1);
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 10, 0), dup(n), &fd);
    k = odbierz(kw);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, folder, (int32_t)strlen(w->nazwa), 1, 0, 0, 0), dup(tam), &fd);
    EXPECT(k.b == 0 && do_nadz.typ == C1_KOM_SKARB_DO_STREFY && do_nadz.obiekt == plik && do_nadz.b == C1_PS_TRYB_ZAPISZ);
    k = odbierz(kn);
    EXPECT(k.typ == C1_KOM_DOK_WYBRANY && k.a == 1);
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 10, 0), dup(n), &fd);
    k = odbierz(kw);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, 0, 0, 0, 0, 0, 0), -1, &fd);
    k = odbierz(kn);
    EXPECT(k.typ == C1_KOM_DOK_WYBRANY && k.obiekt == 0 && k.a == 0); /* cancelled */
    close(n);
    close(zla);
    close(tam);
}

/* 0.28.5 (ADR 0104): "Dodaj plik z Plików…" on a zone's window — the shell asks for that zone; the picker hears which one,
 * and the file picked there may go to a zone, no other file. */
void test_wybor_strefy(int *kn, uint32_t obcy, uint32_t drugi)
{
    const int32_t z = C1_STREFA_OGOLNA;
    struct c1_komunikat k;
    int kw[2], fd;
    EXPECT(c1_kanal_utworz(kw) == 0);
    memset(&do_nadz, 0, sizeof do_nadz);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && do_nadz.typ == 0); /* an application does not ask for a zone */
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b != 0 && do_nadz.typ == 0); /* the shell — only for a zone */
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_DO_STREFY, obcy, z, C1_PS_TRYB_OTWORZ, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b != 0); /* not picked, not on the desktop */
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, z, 0, 0), -1, &fd);
    EXPECT(k.typ == 0 && do_nadz.typ == C1_KOM_SKARB_URUCHOM && do_nadz.a == C1_APL_WYBOR);
    dostep_nowy_klient(kw[1], C1_PROFIL_WYBOR);
    k = odbierz(kw);
    EXPECT(k.typ == C1_KOM_DOK_PROSBA && k.a == 0 && k.b == 0 && k.c == 0 && k.d == z);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, obcy, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == 0);
    k = odbierz(kn);
    EXPECT(k.typ == C1_KOM_DOK_WYBRANY && k.obiekt == obcy);
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_DO_STREFY, obcy, z, C1_PS_TRYB_OTWORZ, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == 0 && do_nadz.typ == C1_KOM_SKARB_DO_STREFY && do_nadz.obiekt == obcy && do_nadz.a == z);
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_DO_STREFY, drugi, z, C1_PS_TRYB_OTWORZ, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b != 0);
    test_zapis_strefy(kn, kw, drugi);
    dostep_koniec_klienta(kw[1], C1_PROFIL_WYBOR, 1);
    dostep_koniec_klienta(kn[1], C1_PROFIL_GUI, 1);
    close(kw[0]);
    close(kw[1]);
}

/* 0.28.8: the one that asked fell (the shell, a program) before the picker came: the picker hears that nobody waits — before,
 * it opened and refused every file. The next request is a new one. */
void test_wybor_bez_pytajacego(void)
{
    struct c1_komunikat k;
    int kw[2], kn[2], fd;
    EXPECT(c1_kanal_utworz(kw) == 0 && c1_kanal_utworz(kn) == 0);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, C1_TYP_PNG, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == 0);
    dostep_koniec_klienta(kn[1], C1_PROFIL_NOTATKI, 0);
    dostep_nowy_klient(kw[1], C1_PROFIL_WYBOR);
    k = odbierz(kw);
    EXPECT(k.typ == C1_KOM_DOK_PROSBA && k.a == 0 && k.d == 0 && odbierz(kw).typ == 0);
    dostep_koniec_klienta(kw[1], C1_PROFIL_WYBOR, 1);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, C1_TYP_PNG, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == 0);
    dostep_nowy_klient(kw[1], C1_PROFIL_WYBOR);
    EXPECT(odbierz(kw).b == C1_TYP_PNG && odbierz(kw).typ == 0);
    dostep_koniec_klienta(kn[1], C1_PROFIL_NOTATKI, 0);
    dostep_koniec_klienta(kw[1], C1_PROFIL_WYBOR, 1);
    close(kw[0]);
    close(kw[1]);
    close(kn[0]);
    close(kn[1]);
}
