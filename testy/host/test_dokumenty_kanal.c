/* C1 — host test of the user's files: the rights of the channel (dok_kanal.c over a real socketpair), a file for an application
 * after a gesture, the file picker, Podgląd (dostep.c, ADR 0030, 0037) (test_dokumenty.h). */
#define C1_TEST_CZESC
#include "test_dokumenty.h"

/* ---- the channel: rights ---- */

int kan[2];

static int na_pulpicie(const struct c1_dok_wpis *w)
{
    return w->rodzic == C1_FOLDER_PULPIT && w->kosz == 0;
}

struct c1_komunikat zapytaj(int wl, struct c1_komunikat m, int fd, int *zmiana, int *fd_odp)
{
    struct c1_odebrane o;
    struct c1_komunikat k;
    *zmiana = dok_obsluz(kan[1], wl, &m, fd);
    memset(&k, 0, sizeof k);
    *fd_odp = -1;
    if (c1_kanal_odbierz(kan[0], &o) == C1_KANAL_KOMUNIKAT &&
        c1_komunikat_sprawdz(o.dane, o.dlugosc, C1_KIER_OD_SKARBCA, &k) == 0)
        *fd_odp = o.fd;
    else if (o.fd >= 0)
        close(o.fd);
    if (k.typ == C1_KOM_DOK_LISTA) { /* 0.8.1 step 3: the room for files right after every list */
        struct c1_komunikat mk;
        EXPECT(c1_kanal_odbierz(kan[0], &o) == C1_KANAL_KOMUNIKAT && o.fd < 0 &&
               c1_komunikat_sprawdz(o.dane, o.dlugosc, C1_KIER_OD_SKARBCA, &mk) == 0 && mk.typ == C1_KOM_SKARB_MIEJSCE &&
               mk.c == dok_ile());
    }
    return k;
}

void test_prawa(void)
{
    struct c1_komunikat k;
    int zm, fd, mfd;
    uint32_t plik, pulpit;
    EXPECT(c1_kanal_utworz(kan) == 0);
    dok_wczytaj(T0);
    plik = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, "tajne.txt", (const uint8_t *)"sekret", 6, T0);
    pulpit = nowy(C1_FOLDER_PULPIT, C1_DOK_PLIK, "notatka.txt", (const uint8_t *)"hej", 3, T0);
    /* Pliki: everything */
    k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_LISTA && k.b >= 2 && fd >= 0 && !zm);
    close(fd);
    k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, plik, 100, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_TRESC && k.a == 6 && k.b == 0 && c1_kom_u64(k.c, k.d) == 6 && fd >= 0);
    close(fd);
    mfd = c1_memfd_z_danymi("t", "Nowy folder", 11);
    k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_FOLDER, 11, 0, 0, 0), mfd, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == 0 && k.c >= C1_DOK_PIERWSZY && zm);
    /* an import (0.8.0 step 3): Pliki may give the origin "z pendrive'a"; a taken name gets " (2)" before the extension */
    mfd = c1_memfd_z_danymi("t", "tajne.txtABC", 12);
    k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 9, 3, C1_POCH_PENDRIVE, 0),
                mfd, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == 0 && zm && dok_wpis((uint32_t)k.c) != NULL &&
           dok_wpis((uint32_t)k.c)->pochodzenie == C1_POCH_PENDRIVE && strcmp(dok_wpis((uint32_t)k.c)->nazwa, "tajne (2).txt") == 0);
    { /* 0.8.2 step 2: the time it had on the stick — only for a file with another origin, only Pliki */
        uint32_t z = (uint32_t)k.c;
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_CZAS, z, 1700000000, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.a == C1_KOM_DOK_CZAS && k.b == 0 && zm && dok_wpis(z)->zmieniono == 1700000000);
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_CZAS, plik, 1700000000, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_MIEJSCE && !zm && dok_wpis(plik)->zmieniono == T0); /* made in C1: its own time */
        k = zapytaj(C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_CZAS, z, 1600000000, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA && !zm && dok_wpis(z)->zmieniono == 1700000000);
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_CZAS, z, 1600000000, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA && !zm);
        EXPECT(dok_ustaw_czas(z, 0) == C1_DOK_BLAD_MIEJSCE && dok_ustaw_czas(z, C1_DOK_CZAS_MAKS + 1) == C1_DOK_BLAD_MIEJSCE &&
               dok_ustaw_czas(999999, 5) == C1_DOK_BLAD_BRAK);
    }
    mfd = c1_memfd_z_danymi("t", "Nowy folder", 11); /* the size does not match the message */
    k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_FOLDER, 10, 0, 0, 0), mfd, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == C1_MAG_ARG && !zm);
    /* the desktop: only the Pulpit folder, no content */
    k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_LISTA && k.b == dok_wybierz(na_pulpicie, wybrane) && fd >= 0);
    if (fd >= 0) {
        static uint8_t buf[C1_DOK_LISTA_MAKS];
        uint32_t kosz;
        int n, jest = 0;
        EXPECT(c1_memfd_czytaj(fd, buf, (size_t)k.a) == 0 &&
               (n = c1_dok_lista_czytaj(buf, (size_t)k.a, wybrane, C1_DOK_MAKS, &kosz)) == k.b);
        for (int i = 0; i < k.b; i++) {
            EXPECT(wybrane[i].rodzic == C1_FOLDER_PULPIT); /* never a name from another folder */
            jest |= wybrane[i].id == pulpit;
        }
        EXPECT(jest);
        close(fd);
    }
    k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, pulpit, 100, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == C1_DOK_BLAD_PRAWA && fd < 0);
    { /* 0.8.2 step 6: the desktop moves a file of Pulpit into a folder of Pulpit (dropped on it) — nowhere else */
        uint32_t fp = nowy(C1_FOLDER_PULPIT, C1_DOK_FOLDER, "Na pulpicie", NULL, 0, T0);
        uint32_t fd2 = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, "W dokumentach", NULL, 0, T0);
        uint32_t pp = nowy(C1_FOLDER_PULPIT, C1_DOK_PLIK, "do folderu.txt", NULL, 0, T0);
        EXPECT(fp != 0 && fd2 != 0 && pp != 0);
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_PRZENIES, pp, (int32_t)fd2, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK && !zm && dok_wpis(pp)->rodzic == C1_FOLDER_PULPIT);
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_PRZENIES, pp, pp, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK && !zm); /* a file is no folder */
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_PRZENIES, plik, (int32_t)fp, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK && !zm); /* a file it does not see */
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_PRZENIES, pp, (int32_t)fp, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == 0 && zm && dok_wpis(pp)->rodzic == fp);
        EXPECT(dok_usun_na_zawsze(pp) == C1_DOK_BLAD_BRAK && dok_do_kosza(pp, T0) == 0 && dok_do_kosza(fp, T0) == 0 &&
               dok_do_kosza(fd2, T0) == 0);
        /* Pliki: back from Kosz into the folder it was dropped on (DOK_PRZYWROC a) */
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_PRZYWROC, pp, C1_FOLDER_MUZYKA, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == 0 && zm && dok_wpis(pp)->rodzic == C1_FOLDER_MUZYKA && dok_widoczny(pp));
        EXPECT(dok_usun_na_zawsze(fp) == 0 && dok_usun_na_zawsze(fd2) == 0);
    }
    k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_KOSZ, plik, 0, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == C1_DOK_BLAD_BRAK && !zm && dok_widoczny(plik));
    k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_KOSZ, pulpit, 0, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == 0 && zm && !dok_widoczny(pulpit));
    k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_PRZYWROC, pulpit, 0, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && !zm);
    { /* 0.18.0: "Nowy folder" from the desktop's menu — a folder in Pulpit (a taken name gets " (2)"), nothing else */
        uint32_t f1, f2;
        mfd = c1_memfd_z_danymi("t", "Nowy folder", 11);
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_PULPIT, C1_DOK_FOLDER, 11, 0, 0, 0), mfd, &zm, &fd);
        f1 = (uint32_t)k.c;
        EXPECT(k.b == 0 && zm && dok_wpis(f1) != NULL && dok_wpis(f1)->rodzic == C1_FOLDER_PULPIT &&
               dok_wpis(f1)->rodzaj == C1_DOK_FOLDER && dok_wpis(f1)->tworca == C1_PROFIL_GUI);
        mfd = c1_memfd_z_danymi("t", "Nowy folder", 11);
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_PULPIT, C1_DOK_FOLDER, 11, 0, 0, 0), mfd, &zm, &fd);
        f2 = (uint32_t)k.c;
        EXPECT(k.b == 0 && zm && dok_wpis(f2) != NULL && strcmp(dok_wpis(f2)->nazwa, "Nowy folder (2)") == 0);
        mfd = c1_memfd_z_danymi("t", "plik.txtabc", 11); /* NEGATIVE: a file (with content) */
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_PULPIT, C1_DOK_PLIK, 8, 3, 0, 0), mfd, &zm, &fd);
        EXPECT(k.b < 0 && !zm);
        mfd = c1_memfd_z_danymi("t", "Nowy folder", 11); /* NEGATIVE: another folder */
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, 11, 0, 0, 0), mfd, &zm, &fd);
        EXPECT(k.b < 0 && !zm);
        mfd = c1_memfd_z_danymi("t", "Nowy folder", 11); /* NEGATIVE: inside a folder of Pulpit */
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, f1, C1_DOK_FOLDER, 11, 0, 0, 0), mfd, &zm, &fd);
        EXPECT(k.b < 0 && !zm);
        mfd = c1_memfd_z_danymi("t", "Nowy folder", 11); /* NEGATIVE: an origin other than C1 */
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_PULPIT, C1_DOK_FOLDER, 11, 0, C1_POCH_PENDRIVE, 0),
                    mfd, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA && !zm);
        EXPECT(dok_do_kosza(f1, T0) == 0 && dok_do_kosza(f2, T0) == 0 && dok_usun_na_zawsze(f1) == 0 &&
               dok_usun_na_zawsze(f2) == 0);
    }
    { /* 0.11.0 step 2 (ADR 0052): nadzorca's channel for the zones — only a new file in Pobrane with a zone's origin */
        const int z = C1_POCH_STREFA_OD + C1_STREFA_OGOLNA;
        mfd = c1_memfd_z_danymi("t", "plik.pdf%PDF-1.4", 16);
        k = zapytaj(C1_WL_POBRANIA, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_POBRANE, C1_DOK_PLIK, 8, 8, z, 0), mfd, &zm, &fd);
        EXPECT(k.b == 0 && zm && dok_wpis((uint32_t)k.c) != NULL && dok_wpis((uint32_t)k.c)->pochodzenie == z &&
               dok_wpis((uint32_t)k.c)->rodzic == C1_FOLDER_POBRANE && dok_wpis((uint32_t)k.c)->typ == C1_TYP_PDF &&
               dok_wpis((uint32_t)k.c)->tworca == c1_strefa(C1_STREFA_OGOLNA)->profil &&
               strcmp(c1_poch_nazwa(dok_wpis((uint32_t)k.c)->pochodzenie), "z przeglądarki · Ogólna") == 0);
        mfd = c1_memfd_z_danymi("t", "plik.pdfabc", 11); /* another folder */
        k = zapytaj(C1_WL_POBRANIA, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 8, 3, z, 0), mfd, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK && !zm);
        mfd = c1_memfd_z_danymi("t", "plik.pdfabc", 11); /* the origin of C1 */
        k = zapytaj(C1_WL_POBRANIA, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_POBRANE, C1_DOK_PLIK, 8, 3, 0, 0), mfd, &zm, &fd);
        EXPECT(k.b != 0 && !zm);
        mfd = c1_memfd_z_danymi("t", "Folder", 6);
        k = zapytaj(C1_WL_POBRANIA, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_POBRANE, C1_DOK_FOLDER, 6, 0, 0, 0), mfd, &zm, &fd);
        EXPECT(k.b != 0 && !zm);
        k = zapytaj(C1_WL_POBRANIA, c1_komunikat_nowy(C1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == C1_DOK_BLAD_PRAWA && fd < 0);
        k = zapytaj(C1_WL_POBRANIA, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, plik, 100, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA && fd < 0);
        k = zapytaj(C1_WL_POBRANIA, c1_komunikat_nowy(C1_KOM_DOK_KOSZ, plik, 0, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA && !zm);
        mfd = c1_memfd_z_danymi("t", "plik.pdfabc", 11); /* Pliki may not give a zone's origin */
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_POBRANE, C1_DOK_PLIK, 8, 3, z, 0), mfd, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK && !zm);
        EXPECT(!dok_moze_listowac(C1_WL_POBRANIA));
    }
    { /* 0.11.0 step 3: "Wyślij do" a session — C1_WL_DO_STREF may read that file, put a new version next to it */
        extern struct c1_komunikat do_nadz;
        extern int do_nadz_fd;
        uint8_t wb[C1_DOK_WPIS_BAJTY];
        struct c1_dok_wpis wd;
        const int z = C1_POCH_STREFA_OD + C1_STREFA_BANK;
        uint32_t nowa;
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_DO_STREFY, plik, C1_STREFA_BANK, 1, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == 0 && !zm && do_nadz.typ == C1_KOM_SKARB_DO_STREFY && do_nadz.obiekt == plik && do_nadz.a == C1_STREFA_BANK &&
               do_nadz.b == 1 && do_nadz_fd >= 0 && c1_memfd_czytaj(do_nadz_fd, wb, sizeof wb) == 0 &&
               c1_dok_wpis_czytaj(wb, &wd) == 0 && wd.id == plik && strcmp(wd.nazwa, "tajne.txt") == 0);
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_DO_STREFY, plik, C1_STREFA_POBIERANIE, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA); /* a zone without a window */
        k = zapytaj(C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_DO_STREFY, plik, C1_STREFA_BANK, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK); /* the desktop: only files of Pulpit */
        k = zapytaj(C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_DO_STREFY, plik, C1_STREFA_BANK, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA);
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, plik, 100, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.typ == C1_KOM_DOK_TRESC && k.a == 6 && fd >= 0);
        if (fd >= 0)
            close(fd);
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, pulpit, 100, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK && fd < 0); /* not given to a zone */
        mfd = c1_memfd_z_danymi("t", "tajne.txtZMIANA", 15);
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 9, 6, z, 0), mfd, &zm, &fd);
        nowa = (uint32_t)k.c;
        EXPECT(k.b == 0 && zm && dok_wpis(nowa) != NULL && strcmp(dok_wpis(nowa)->nazwa, "tajne (3).txt") == 0 &&
               dok_wpis(nowa)->pochodzenie == z && dok_wpis(nowa)->tworca == c1_strefa(C1_STREFA_BANK)->profil);
        mfd = c1_memfd_z_danymi("t", "x.txtZMIANA", 11);
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_PLIK, 5, 6, z, 0), mfd, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK && !zm); /* not next to a file given to a zone */
        mfd = c1_memfd_z_danymi("t", "x.txtZMIANA", 11);
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 5, 6, 0, 0), mfd, &zm, &fd);
        EXPECT(k.b != 0 && !zm); /* only with a zone's origin */
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_KOSZ, plik, 0, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA && !zm && dok_wpis(plik)->kosz == 0); /* 0.28.5: nothing into Kosz… */
        mfd = c1_memfd_z_danymi("t", "tajne.txt", 9);
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_NAZWA, nowa, 9, 0, 0, 0, 0), mfd, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA && !zm); /* …and no other name */
        mfd = c1_memfd_z_danymi("t", "Ctrl+S", 6);
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_ZAPISZ, pulpit, 6, 0, 1, 0, 0), mfd, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_BRAK && !zm); /* new content: only of a file given to a zone… */
        mfd = c1_memfd_z_danymi("t", "Ctrl+S", 6);
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_ZAPISZ, plik, 6, 0, 1, (int32_t)wd.generacja, 0), mfd, &zm, &fd);
        EXPECT(k.b == 0 && zm && dok_wpis(plik)->generacja == wd.generacja + 1); /* …in the file itself (ADR 0104) */
        k = zapytaj(C1_WL_DO_STREF, c1_komunikat_nowy(C1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_PRAWA && fd < 0);
    }
    /* anyone else: nothing at all */
    k = zapytaj(C1_PROFIL_KALKULATOR, c1_komunikat_nowy(C1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == C1_DOK_BLAD_PRAWA && fd < 0);
    k = zapytaj(C1_PROFIL_ZEGAR, c1_komunikat_nowy(C1_KOM_DOK_OPROZNIJ, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && dok_w_koszu() == 2);
    EXPECT(dok_moze_listowac(C1_PROFIL_PLIKI) && dok_moze_listowac(C1_PROFIL_GUI) && !dok_moze_listowac(C1_PROFIL_EKRAN));
    close(kan[0]);
    close(kan[1]);
}

/* ---- a file for an application after a gesture, the file picker (ADR 0030) ---- */

/* The request on channel `kanal`; the reply read from it (typ 0: none). */
struct c1_komunikat na(int *kanal, int wl, struct c1_komunikat m, int fd, int *fd_odp)
{
    struct c1_odebrane o;
    struct c1_komunikat k;
    dok_obsluz(kanal[1], wl, &m, fd);
    memset(&k, 0, sizeof k);
    *fd_odp = -1;
    if (c1_kanal_odbierz(kanal[0], &o) == C1_KANAL_KOMUNIKAT && c1_komunikat_sprawdz(o.dane, o.dlugosc, C1_KIER_OD_SKARBCA, &k) == 0)
        *fd_odp = o.fd;
    else if (o.fd >= 0)
        close(o.fd);
    if (k.typ == C1_KOM_DOK_LISTA) { /* 0.8.1 step 3: the room for files right after every list */
        struct c1_komunikat mk;
        EXPECT(c1_kanal_odbierz(kan[0], &o) == C1_KANAL_KOMUNIKAT && o.fd < 0 &&
               c1_komunikat_sprawdz(o.dane, o.dlugosc, C1_KIER_OD_SKARBCA, &mk) == 0 && mk.typ == C1_KOM_SKARB_MIEJSCE &&
               mk.c == dok_ile());
    }
    return k;
}

/* The next message waiting on a channel (typ 0: none). */
struct c1_komunikat odbierz(int *kanal)
{
    struct c1_odebrane o;
    struct c1_komunikat k;
    memset(&k, 0, sizeof k);
    if (c1_kanal_odbierz(kanal[0], &o) == C1_KANAL_KOMUNIKAT)
        c1_komunikat_sprawdz(o.dane, o.dlugosc, C1_KIER_OD_SKARBCA, &k);
    if (o.fd >= 0)
        close(o.fd);
    return k;
}

/* How many entries the client sees (its list), -1 when refused. */
static int widzi(int *kanal, int wl, uint32_t szukany, int *jest)
{
    static uint8_t buf[C1_DOK_LISTA_MAKS];
    uint32_t kosz;
    int fd, n;
    struct c1_komunikat k = na(kanal, wl, c1_komunikat_nowy(C1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0), -1, &fd);
    *jest = 0;
    if (k.typ != C1_KOM_DOK_LISTA || fd < 0)
        return -1;
    n = c1_memfd_czytaj(fd, buf, (size_t)k.a) == 0 ? c1_dok_lista_czytaj(buf, (size_t)k.a, wybrane, C1_DOK_MAKS, &kosz) : -1;
    close(fd);
    for (int i = 0; i < n; i++)
        *jest |= wybrane[i].id == szukany;
    return n;
}

static void test_notatki(int *kn, uint32_t obcy, uint32_t *wlasny)
{
    struct c1_komunikat k;
    const struct c1_dok_wpis *w;
    int fd, jest, mfd;
    EXPECT(widzi(kn, C1_PROFIL_NOTATKI, obcy, &jest) == 0 && !jest); /* nothing of anyone else */
    mfd = c1_memfd_z_danymi("t", "Zakupymleko", 11);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 6, 5, 0, 0), mfd, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == 0 && k.c >= C1_DOK_PIERWSZY);
    *wlasny = (uint32_t)k.c;
    w = dok_wpis(*wlasny);
    EXPECT(w != NULL && w->tworca == C1_PROFIL_NOTATKI && dok_wpis(w->rodzic) != NULL &&
           strcmp(dok_wpis(w->rodzic)->nazwa, "Notatki") == 0 && dok_wpis(w->rodzic)->rodzic == C1_FOLDER_DOKUMENTY);
    mfd = c1_memfd_z_danymi("t", "Zakupyjajka", 11); /* the second note: the same folder, the name gets (2) */
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 6, 5, 0, 0), mfd, &fd);
    EXPECT(k.b == 0 && dok_wpis((uint32_t)k.c) != NULL && dok_wpis((uint32_t)k.c)->rodzic == w->rodzic &&
           strcmp(dok_wpis((uint32_t)k.c)->nazwa, "Zakupy (2)") == 0);
    mfd = c1_memfd_z_danymi("t", "Zakupy", 6); /* renamed to a taken name: (2)… when asked for, else refused */
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_NAZWA, (uint32_t)k.c, 6, 0, 0, 0, 0), mfd, &fd);
    EXPECT(k.b == C1_DOK_BLAD_ZAJETA);
    mfd = c1_memfd_z_danymi("t", "Zakupy", 6);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_NAZWA, k.obiekt, 6, 1, 0, 0, 0), mfd, &fd);
    EXPECT(k.b == 0 && strcmp(dok_wpis(k.obiekt)->nazwa, "Zakupy (2)") == 0);
    EXPECT(widzi(kn, C1_PROFIL_NOTATKI, *wlasny, &jest) == 2 && jest);
    /* negative: a folder, another folder, someone else's file */
    mfd = c1_memfd_z_danymi("t", "Inne", 4);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, 4, 0, 0, 0), mfd, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK);
    mfd = c1_memfd_z_danymi("t", "Inne", 4);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_PLIK, 4, 0, 0, 0), mfd, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK);
    /* only Pliki gives an origin other than C1 (an import from a stick) */
    mfd = c1_memfd_z_danymi("t", "Inne", 4);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 4, 0, C1_POCH_PENDRIVE, 0),
           mfd, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, obcy, 100, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == C1_DOK_BLAD_BRAK && fd < 0);
    mfd = c1_memfd_z_danymi("t", "x", 1);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_ZAPISZ, obcy, 1, 0, 0, 0, 0), mfd, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && dok_wpis(obcy)->rozmiar == 6);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_PRZENIES, *wlasny, C1_FOLDER_PULPIT, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, *wlasny, C1_APL_NOTATKI, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA); /* only Pliki and the desktop open files in applications */
}

static void test_otworz(int *kn, uint32_t obcy, uint32_t na_pulpicie_id)
{
    struct c1_komunikat k;
    int fd, jest;
    memset(&do_nadz, 0, sizeof do_nadz);
    k = na(kn, C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, obcy, C1_APL_KALKULATOR, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && do_nadz.typ == 0); /* Kalkulator does not open text */
    k = na(kn, C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, C1_FOLDER_DOKUMENTY, C1_APL_NOTATKI, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && do_nadz.typ == 0); /* a standard folder is no file (the message check refuses it too) */
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, obcy, C1_APL_NOTATKI, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && do_nadz.typ == 0); /* the desktop: only files of the Pulpit folder */
    k = na(kn, C1_PROFIL_GUI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, na_pulpicie_id, C1_APL_NOTATKI, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == 0 && do_nadz.typ == C1_KOM_SKARB_URUCHOM && do_nadz.obiekt == na_pulpicie_id && do_nadz.a == C1_APL_NOTATKI);
    k = na(kn, C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, obcy, C1_APL_NOTATKI, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == 0 && do_nadz.obiekt == obcy);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, obcy, 100, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == C1_KOM_DOK_TRESC && k.a == 6 && fd >= 0); /* given: Notatki may read it now */
    if (fd >= 0)
        close(fd);
    EXPECT(widzi(kn, C1_PROFIL_NOTATKI, obcy, &jest) == 4 && jest);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_KOSZ, obcy, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && dok_widoczny(obcy)); /* Kosz: only its own files */
    EXPECT(!dostep_ma(C1_PROFIL_ZEGAR, obcy));
    dostep_koniec_klienta(kn[1], C1_PROFIL_NOTATKI, 1); /* Notatki closed: what it was given is gone */
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, obcy, 100, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && fd < 0);
}

static void test_wybor(int *kn, uint32_t obcy, uint32_t folder)
{
    int kw[2], kn2[2], fd;
    struct c1_komunikat k;
    EXPECT(c1_kanal_utworz(kw) == 0 && c1_kanal_utworz(kn2) == 0);
    memset(&do_nadz, 0, sizeof do_nadz);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, obcy, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && !dostep_ma(C1_PROFIL_NOTATKI, obcy)); /* nobody asked */
    k = na(kn, C1_PROFIL_KALKULATOR, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && do_nadz.typ == 0);
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, C1_TYP_TEKST, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == 0 && do_nadz.typ == C1_KOM_SKARB_URUCHOM && do_nadz.a == C1_APL_WYBOR && do_nadz.obiekt == 0);
    k = na(kn2, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_CZEKA); /* one request at a time */
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, obcy, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA); /* only the picker answers */
    dostep_nowy_klient(kw[1], C1_PROFIL_WYBOR); /* the picker started: it learns who asks */
    k = odbierz(kw);
    EXPECT(k.typ == C1_KOM_DOK_PROSBA && k.a == C1_APL_NOTATKI && k.b == C1_TYP_TEKST);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, folder, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && odbierz(kn).typ == 0); /* a folder is not a file */
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, obcy, 10, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && fd < 0); /* names only, never content */
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, obcy, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == 0);
    k = odbierz(kn);
    EXPECT(k.typ == C1_KOM_DOK_WYBRANY && k.obiekt == obcy && dostep_ma(C1_PROFIL_NOTATKI, obcy));
    /* asked again, the picker closes without an answer: cancelled */
    k = na(kn, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(odbierz(kw).typ == C1_KOM_DOK_PROSBA); /* the picker still runs: it gets the request at once */
    dostep_koniec_klienta(kw[1], C1_PROFIL_WYBOR, 1);
    k = odbierz(kn);
    EXPECT(k.typ == C1_KOM_DOK_WYBRANY && k.obiekt == 0);
    k = na(kn2, C1_PROFIL_NOTATKI, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, C1_TYP_PNG, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == 0); /* free again */
    dostep_nowy_klient(kw[1], C1_PROFIL_WYBOR);
    EXPECT(odbierz(kw).b == C1_TYP_PNG);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, obcy, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && odbierz(kn2).typ == 0); /* text, but PNG was asked for */
    dostep_koniec_klienta(kn2[1], C1_PROFIL_NOTATKI, 0); /* the one that asked is gone: the request with it… */
    k = odbierz(kw);
    EXPECT(k.typ == C1_KOM_DOK_PROSBA && k.a == 0 && k.d == 0); /* …and the picker hears that it may close (0.28.8) */
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, 0, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK);
    dostep_koniec_klienta(kw[1], C1_PROFIL_WYBOR, 1);
    close(kw[0]);
    close(kw[1]);
    close(kn2[0]);
    close(kn2[1]);
}

/* 0.8.2 step 4 (ADR 0037): Podgląd sees the pictures of the folders of the files the user opened in it — read only, and
 * Kosz (D2) — nothing else: no text beside them, no other folder, nothing without a gesture, nothing after it closes. */
static void test_podglad(int *kn, uint32_t tekst, uint32_t folder)
{
    static const uint8_t png[16] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
    int kw[2], fd, jest;
    struct c1_komunikat k;
    uint32_t a = nowy(C1_FOLDER_OBRAZY, C1_DOK_PLIK, "a.png", png, sizeof png, T0);
    uint32_t b = nowy(C1_FOLDER_OBRAZY, C1_DOK_PLIK, "b.png", png, sizeof png, T0);
    uint32_t t = nowy(C1_FOLDER_OBRAZY, C1_DOK_PLIK, "opis.txt", (const uint8_t *)"Morze", 5, T0);
    uint32_t c = nowy(folder, C1_DOK_PLIK, "c.png", png, sizeof png, T0);
    uint32_t d = nowy(C1_FOLDER_OBRAZY, C1_DOK_PLIK, "d.png", png, sizeof png, T0);
    EXPECT(a && b && t && c && d && dok_do_kosza(d, T0) == 0 && dok_wpis(a)->typ == C1_TYP_PNG);
    EXPECT(c1_dok_domyslna(C1_TYP_PNG) == C1_APL_PODGLAD && c1_dok_domyslna(C1_TYP_WEBP) == C1_APL_PODGLAD &&
           c1_dok_otwiera(C1_APL_PODGLAD, C1_TYP_GIF) && !c1_dok_otwiera(C1_APL_PODGLAD, C1_TYP_TEKST) &&
           !c1_dok_otwiera(C1_APL_PODGLAD, C1_TYP_PDF));
    /* no gesture yet: nothing */
    EXPECT(widzi(kn, C1_PROFIL_PODGLAD, a, &jest) == 0 && !jest);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, a, 100, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && fd < 0);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_KOSZ, a, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && dok_wpis(a)->kosz == 0);
    /* a double click on a.png in Pliki: Podgląd gets it, and the pictures of Obrazy around it */
    memset(&do_nadz, 0, sizeof do_nadz);
    k = na(kn, C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, t, C1_APL_PODGLAD, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && do_nadz.typ == 0); /* Podgląd does not open text */
    k = na(kn, C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, a, C1_APL_NOTATKI, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && do_nadz.typ == 0); /* Notatki do not open pictures */
    k = na(kn, C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, a, C1_APL_PODGLAD, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == 0 && do_nadz.typ == C1_KOM_SKARB_URUCHOM && do_nadz.obiekt == a && do_nadz.a == C1_APL_PODGLAD);
    EXPECT(widzi(kn, C1_PROFIL_PODGLAD, b, &jest) == 2 && jest); /* a and b: not the text, not d in Kosz, not c */
    EXPECT(widzi(kn, C1_PROFIL_PODGLAD, t, &jest) == 2 && !jest);
    EXPECT(widzi(kn, C1_PROFIL_PODGLAD, c, &jest) == 2 && !jest);
    EXPECT(widzi(kn, C1_PROFIL_PODGLAD, d, &jest) == 2 && !jest);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, b, 100, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == C1_KOM_DOK_TRESC && k.a == (int32_t)sizeof png && fd >= 0);
    if (fd >= 0)
        close(fd);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, t, 100, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && fd < 0); /* the text beside them */
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, c, 100, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && fd < 0); /* another folder */
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, d, 100, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && fd < 0); /* Kosz */
    /* read only: no change but Kosz */
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_PRZENIES, b, C1_FOLDER_PULPIT, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_OPROZNIJ, 0, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && dok_wpis(d) != NULL);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_USUN, d, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA && dok_wpis(d) != NULL);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_OTWORZ, b, C1_APL_PODGLAD, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_PRAWA);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_KOSZ, t, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && dok_wpis(t)->kosz == 0);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_KOSZ, b, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == 0 && dok_wpis(b)->kosz != 0); /* D2: Delete puts the picture shown in Kosz */
    EXPECT(widzi(kn, C1_PROFIL_PODGLAD, b, &jest) == 1 && !jest);
    /* "Otwórz…": the file picker with pictures only — a text is refused, c.png given with its folder */
    EXPECT(c1_kanal_utworz(kw) == 0);
    k = na(kn, C1_PROFIL_PODGLAD, c1_komunikat_nowy(C1_KOM_DOK_WYBIERZ, 0, 0, C1_RODZINA_OBRAZY, 0, 0, 0), -1, &fd);
    EXPECT(k.typ == 0 && do_nadz.typ == C1_KOM_SKARB_URUCHOM && do_nadz.a == C1_APL_WYBOR);
    dostep_nowy_klient(kw[1], C1_PROFIL_WYBOR);
    k = odbierz(kw);
    EXPECT(k.typ == C1_KOM_DOK_PROSBA && k.a == C1_APL_PODGLAD && k.b == 0 && k.c == C1_RODZINA_OBRAZY);
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, tekst, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == C1_DOK_BLAD_BRAK && odbierz(kn).typ == 0); /* not a picture */
    k = na(kw, C1_PROFIL_WYBOR, c1_komunikat_nowy(C1_KOM_DOK_WYBRANO, c, 0, 0, 0, 0, 0), -1, &fd);
    EXPECT(k.b == 0 && odbierz(kn).typ == C1_KOM_DOK_WYBRANY);
    EXPECT(widzi(kn, C1_PROFIL_PODGLAD, c, &jest) == 2 && jest); /* a (Obrazy) and c (its folder) */
    dostep_koniec_klienta(kw[1], C1_PROFIL_WYBOR, 1);
    close(kw[0]);
    close(kw[1]);
    /* Podgląd closed: nothing left */
    dostep_koniec_klienta(kn[1], C1_PROFIL_PODGLAD, 1);
    EXPECT(widzi(kn, C1_PROFIL_PODGLAD, a, &jest) == 0 && !jest);
}

void test_dostep(void)
{
    int kn[2];
    uint32_t obcy, pulpit, wlasny, folder;
    EXPECT(c1_kanal_utworz(kn) == 0);
    dok_wczytaj(T0);
    obcy = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, "list.txt", (const uint8_t *)"Droga!", 6, T0);
    pulpit = nowy(C1_FOLDER_PULPIT, C1_DOK_PLIK, "na pulpicie", (const uint8_t *)"hej", 3, T0);
    folder = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, "Projekt", NULL, 0, T0);
    test_notatki(kn, obcy, &wlasny);
    test_otworz(kn, obcy, pulpit);
    test_wybor(kn, obcy, folder);
    test_wybor_strefy(kn, obcy, wlasny);
    test_wybor_bez_pytajacego();
    test_podglad(kn, obcy, folder);
    EXPECT(c1_dok_otwiera(C1_APL_NOTATKI, C1_TYP_TEKST) && !c1_dok_otwiera(C1_APL_NOTATKI, C1_TYP_PNG) &&
           c1_dok_otwiera(C1_APL_PLIKI, C1_TYP_PDF) && !c1_dok_otwiera(C1_APL_WYBOR, C1_TYP_TEKST) &&
           !c1_dok_otwiera(C1_APL_PLIKI, 0) && !c1_dok_otwiera(C1_APL_PLIKI, C1_TYPY_MAKS + 1));
    /* 0.30.0: what a window takes — every type an application opens, and only these */
    for (int t = 0; t <= C1_TYPY_MAKS + 1; t++)
        for (int a = 1; a <= C1_APL_MAKS; a++)
            EXPECT((c1_dok_maska(t) >> (a - 1) & 1) == (a != C1_APL_PLIKI && c1_dok_otwiera(a, t)) && (c1_dok_maska(t) == 0 || c1_dok_maska(t) < 1 << C1_APL_MAKS));
    EXPECT(c1_dok_aplikacja(C1_APL_NOTATKI) && c1_dok_aplikacja(C1_APL_PODGLAD) && c1_dok_aplikacja(C1_APL_MUZYKA) &&
           !c1_dok_aplikacja(C1_APL_PLIKI) && !c1_dok_aplikacja(C1_APL_ZEGAR) && !c1_dok_aplikacja(C1_PROGRAM_STREFY + 1));
    EXPECT(c1_dok_domyslna(C1_TYP_TEKST) == C1_APL_NOTATKI && c1_dok_domyslna(C1_TYP_ZIP) == C1_APL_PLIKI);
    close(kn[0]);
    close(kn[1]);
}
