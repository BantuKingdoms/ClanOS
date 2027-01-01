/* C1 — host test of the service protocol, part 2 (test_komunikat.h): nadzorca, the channel helpers over real
 * socketpairs, Pliki, opening files, the USB stick, dekoder. */
#define C1_TEST_CZESC
#include "test_komunikat.h"
#include "c1_mapa.h"

void do_nadzorcy(void)
{
    EXPECT(ok(K(C1_KOM_URUCHOM, 0, C1_APL_USTAWIENIA, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_URUCHOM, 0, C1_APL_ZASOBY, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(zle(K(C1_KOM_URUCHOM, 0, C1_APL_MAKS + 1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_WYLACZ, 0, 1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_WYLACZ, 0, 2, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_WYLACZ, 0, 4, 0, 0, 0, 0), C1_KIER_DO_NADZORCY)); /* 0.30.0: "Wyloguj" */
    EXPECT(zle(K(C1_KOM_WYLACZ, 0, 5, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_TEST_PROBA, 0, C1_PROFIL_NOTATKI, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_TEST_PROBA, 0, 0, 0, 0, 0, 0), C1_KIER_DO_NADZORCY)); /* nadzorca's own sandbox */
    EXPECT(zle(K(C1_KOM_TEST_PROBA, 0, -1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_TEST_PROBA, 0, C1_PROFIL_MAKS + 1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_TEST_PROBA, 0, 0, 1, 0, 0, 0), C1_KIER_DO_NADZORCY));
    /* 0.9.0: a channel to skarbiec for the test program, as one owner (a profile) */
    EXPECT(ok(K(C1_KOM_TEST_SKARB, 0, C1_PROFIL_PLIKI, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(zle(K(C1_KOM_TEST_SKARB, 0, 0, 0, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_TEST_SKARB, 0, C1_PROFIL_MAKS + 1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_TEST_SKARB, 1, C1_PROFIL_PLIKI, 0, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_TEST_SKARB, 0, C1_PROFIL_PLIKI, 1, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_TEST_SKARB, 0, C1_PROFIL_PLIKI, 0, 0, 0, 0), C1_KIER_OD_NADZORCY) &&
           zle(K(C1_KOM_TEST_SKARB, 0, C1_PROFIL_PLIKI, 0, 0, 0, 0), C1_KIER_DO_SKARBCA));
    EXPECT(ok(K(C1_KOM_TEST_WYNIK, 0, -1, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_TEST_WYNIK, 0, 256, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_KLIENT, C1_KIER_STEROWANIE));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_POWIERZCHNIA, C1_KIER_DO_EKRANU));
    EXPECT(!c1_komunikat_z_deskryptorem(C1_KOM_ZATWIERDZ, C1_KIER_DO_EKRANU));
}

/* Real channel: credentials of the sender, a passed descriptor, extra descriptors closed. */
void kanal(void)
{
    int para[2], fd = open("/dev/null", O_RDONLY | O_CLOEXEC);
    struct c1_komunikat k = K(C1_KOM_KLIENT, 0, C1_ROLA_WEJSCIE, 0, 1, 0, 0);
    struct c1_odebrane o;

    EXPECT(c1_kanal_utworz(para) == 0);
    EXPECT(c1_kanal_odbierz(para[0], &o) == C1_KANAL_PUSTO);
    EXPECT(c1_kanal_wyslij(para[1], &k, sizeof k, fd) == 0);
    EXPECT(c1_kanal_odbierz(para[0], &o) == C1_KANAL_KOMUNIKAT);
    EXPECT(o.dlugosc == sizeof k && o.fd >= 0 && o.fd != fd && !o.obciete);
    EXPECT(o.ma_nadawce && o.uid == getuid() && o.pid == getpid());
    EXPECT(o.fd >= 0 && (fcntl(o.fd, F_GETFD) & FD_CLOEXEC));
    if (o.fd >= 0)
        close(o.fd);
    /* oversized packet → detected (length > message) */
    {
        unsigned char duzy[100];
        memset(duzy, 1, sizeof duzy);
        EXPECT(c1_kanal_wyslij(para[1], duzy, sizeof duzy, -1) == 0);
        EXPECT(c1_kanal_odbierz(para[0], &o) == C1_KANAL_KOMUNIKAT);
        EXPECT(o.obciete && o.fd < 0);
    }
    /* two descriptors in one packet → the second is closed, packet marked */
    {
        struct msghdr m;
        struct iovec iov = { &k, sizeof k };
        union {
            char b[CMSG_SPACE(2 * sizeof(int))];
            struct cmsghdr a;
        } ctl;
        int dwa[2] = { fd, fd };
        struct cmsghdr *c;
        memset(&m, 0, sizeof m);
        memset(&ctl, 0, sizeof ctl);
        m.msg_iov = &iov;
        m.msg_iovlen = 1;
        m.msg_control = ctl.b;
        m.msg_controllen = sizeof ctl.b;
        c = CMSG_FIRSTHDR(&m);
        c->cmsg_level = SOL_SOCKET;
        c->cmsg_type = SCM_RIGHTS;
        c->cmsg_len = CMSG_LEN(sizeof dwa);
        memcpy(CMSG_DATA(c), dwa, sizeof dwa);
        EXPECT(sendmsg(para[1], &m, 0) == (ssize_t)sizeof k);
        EXPECT(c1_kanal_odbierz(para[0], &o) == C1_KANAL_KOMUNIKAT);
        EXPECT(o.obciete && o.fd >= 0);
        if (o.fd >= 0)
            close(o.fd);
    }
    close(para[1]);
    EXPECT(c1_kanal_odbierz(para[0], &o) == C1_KANAL_KONIEC);
    EXPECT(c1_kanal_wyslij(para[0], &k, sizeof k, -1) == -1 && errno == EPIPE); /* no SIGPIPE */
    close(para[0]);
    close(fd);
}

/* 0.8.0: the user's files (ADR 0029) — ranges, directions, descriptors; Pliki's place from nadzorca */
void pliki(void)
{
    const enum c1_kanal_kierunek DO = C1_KIER_DO_SKARBCA, OD = C1_KIER_OD_SKARBCA;
    const int32_t MB16 = 16 << 20, MB1 = (int32_t)C1_DOK_KAWALEK;
    EXPECT(ok(K(C1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_SPIS, 0, 0, 0, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_DOK_SPIS, 1, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_SPIS, 0, 1, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_CZYTAJ, 100, 1, 0, 0, 0, 0), DO) && ok(K(C1_KOM_DOK_CZYTAJ, C1_DOK_ID_MAKS, MB1, 0, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_CZYTAJ, C1_FOLDER_PULPIT, 10, 0, 0, 0, 0), DO)); /* a standard folder has no content */
    EXPECT(zle(K(C1_KOM_DOK_CZYTAJ, 99, 10, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_CZYTAJ, 100, 0, 0, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_CZYTAJ, 100, MB1 + 1, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_CZYTAJ, 0x80000000u, 1, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, 11, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_NOWY, 150, C1_DOK_PLIK, 127, MB1, 0, 0), DO) && zle(K(C1_KOM_DOK_NOWY, 150, C1_DOK_PLIK, 127, MB1 + 1, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, 11, 5, 0, 0), DO)); /* a folder with content */
    EXPECT(zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_DOKUMENTY, C1_DOK_PLIK, 128, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_NOWY, 0, C1_DOK_PLIK, 3, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_NOWY, 7, C1_DOK_PLIK, 3, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_NOWY, 2, 3, 3, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_NOWY, 2, C1_DOK_PLIK, 3, -1, 0, 0), DO));
    /* the origin (0.8.0 step 3): a file only, a known one */
    EXPECT(ok(K(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_PLIK, 8, 100, C1_POCH_PENDRIVE, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_PLIK, 8, 100, C1_POCH_MAKS + 1, 0), DO) &&
           zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_PLIK, 8, 100, -1, 0), DO) &&
           zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_FOLDER, 8, 0, C1_POCH_PENDRIVE, 0), DO) &&
           zle(K(C1_KOM_DOK_NOWY, C1_FOLDER_OBRAZY, C1_DOK_PLIK, 8, 100, C1_POCH_PENDRIVE, 1), DO));
    EXPECT(ok(K(C1_KOM_DOK_ZAPISZ, 100, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_ZAPISZ, 100, MB16 + 1, 0, 0, 0, 0), DO));
    /* 0.28.5 (ADR 0104): the content as it was into Kosz (c), of the content the client knows (d) */
    EXPECT(ok(K(C1_KOM_DOK_ZAPISZ, 100, 5, 0, 1, 7, 0), DO) && zle(K(C1_KOM_DOK_ZAPISZ, 100, 5, 0, 2, 7, 0), DO) &&
           zle(K(C1_KOM_DOK_ZAPISZ, 100, 5, 0, 1, -1, 0), DO) && zle(K(C1_KOM_DOK_ZAPISZ, 100, 5, 0, 1, 7, 1), DO));
    EXPECT(ok(K(C1_KOM_DOK_NAZWA, 100, 1, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_NAZWA, 100, 0, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_NAZWA, 3, 5, 0, 0, 0, 0), DO)); /* standard folders keep their names */
    EXPECT(ok(K(C1_KOM_DOK_PRZENIES, 100, C1_FOLDER_PULPIT, 0, 0, 0, 0), DO) && ok(K(C1_KOM_DOK_PRZENIES, 100, 101, 0, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_PRZENIES, 100, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_PRZENIES, 100, 50, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_PRZENIES, C1_FOLDER_OBRAZY, 2, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_PRZENIES, 100, 101, 1, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_PRZENIES, 100, 101, 2, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_PRZENIES, 100, 101, 0, 1, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_PRZYWROC, 100, C1_FOLDER_WIDEO, 0, 0, 0, 0), DO) && ok(K(C1_KOM_DOK_PRZYWROC, 100, 101, 0, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_PRZYWROC, 100, 50, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_PRZYWROC, 100, -1, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_PRZYWROC, 100, 0, 1, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_KOSZ, 100, 101, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_KOSZ, 100, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_KOSZ, C1_FOLDER_PULPIT, 0, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_PRZYWROC, 100, 0, 0, 0, 0, 0), DO) && ok(K(C1_KOM_DOK_USUN, 100, 0, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_OPROZNIJ, 0, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_OPROZNIJ, 100, 0, 0, 0, 0, 0), DO));
    /* skarbiec → client */
    EXPECT(ok(K(C1_KOM_DOK_LISTA, 0, C1_DOK_LISTA_NAGL, 0, 0, 0, 0), OD) &&
           ok(K(C1_KOM_DOK_LISTA, 0, C1_DOK_LISTA_MAKS, C1_DOK_MAKS, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_DOK_LISTA, 0, C1_DOK_LISTA_NAGL + 1, 0, 0, 0, 0), OD) && /* length and count must agree */
           zle(K(C1_KOM_DOK_LISTA, 0, C1_DOK_LISTA_NAGL, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_TRESC, 100, 5, 0, 9, 0, 0), OD) && zle(K(C1_KOM_DOK_TRESC, 100, 9, 0, 5, 0, 0), OD));
    EXPECT(ok(K(C1_KOM_DOK_WYNIK, 2, C1_KOM_DOK_NOWY, 0, 150, 0, 0), OD) && ok(K(C1_KOM_DOK_WYNIK, 0, C1_KOM_DOK_SPIS, -22, 0, 0, 0), OD));
    EXPECT(ok(K(C1_KOM_DOK_WYNIK, 100, C1_KOM_DOK_KOSZ, -3, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_DOK_WYNIK, 100, C1_KOM_DOK_KOSZ, 0, 150, 0, 0), OD) && /* a new number only after NOWY */
           zle(K(C1_KOM_DOK_WYNIK, 100, C1_KOM_DOK_KOSZ, -9, 0, 0, 0), OD) &&
           zle(K(C1_KOM_DOK_WYNIK, 100, C1_KOM_DOK_KOSZ, C1_DOK_BLAD_MIN - 1, 0, 0, 0), OD) &&
           zle(K(C1_KOM_DOK_WYNIK, 100, C1_KOM_DOK_LISTA, 0, 0, 0, 0), OD));
    EXPECT(ok(K(C1_KOM_DOK_ZMIANA, 0, 0, 0, 0, 0, 0), OD) && zle(K(C1_KOM_DOK_ZMIANA, 0, 0, 0, 0, 0, 0), DO));
    /* descriptors: names and content in, the list and content out */
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_DOK_NOWY, DO) && c1_komunikat_z_deskryptorem(C1_KOM_DOK_NAZWA, DO) &&
           c1_komunikat_z_deskryptorem(C1_KOM_DOK_ZAPISZ, DO) && !c1_komunikat_z_deskryptorem(C1_KOM_DOK_KOSZ, DO));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_DOK_LISTA, OD) && c1_komunikat_z_deskryptorem(C1_KOM_DOK_TRESC, OD) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_DOK_WYNIK, OD) && !c1_komunikat_z_deskryptorem(C1_KOM_DOK_LISTA, DO));
    /* starting Pliki at a place: only Pliki takes one */
    EXPECT(ok(K(C1_KOM_URUCHOM, 0, C1_APL_PLIKI, 150, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           ok(K(C1_KOM_URUCHOM, 0, C1_APL_PLIKI, 0, 1, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(zle(K(C1_KOM_URUCHOM, 0, C1_APL_PLIKI, 150, 1, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_URUCHOM, 0, C1_APL_ZEGAR, 150, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_URUCHOM, 0, C1_APL_PLIKI, 50, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_PLIKI_POKAZ, 0, 150, 0, 0, 0, 0), C1_KIER_OD_NADZORCY) &&
           ok(K(C1_KOM_PLIKI_POKAZ, 0, 0, 1, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_PLIKI_POKAZ, 0, 150, 1, 0, 0, 0), C1_KIER_OD_NADZORCY) &&
           zle(K(C1_KOM_PLIKI_POKAZ, 0, 150, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    /* 0.8.2 step 5: "Zmień nazwę" on the desktop — Pliki at an entry with its name field (C1_PLIKI_NAZWA), never without one */
    EXPECT(ok(K(C1_KOM_URUCHOM, 0, C1_APL_PLIKI, 150, C1_PLIKI_NAZWA, 0, 0), C1_KIER_DO_NADZORCY) &&
           ok(K(C1_KOM_PLIKI_POKAZ, 0, 150, C1_PLIKI_NAZWA, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_URUCHOM, 0, C1_APL_PLIKI, 0, C1_PLIKI_NAZWA, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_URUCHOM, 0, C1_APL_PLIKI, 150, 3, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_URUCHOM, 0, C1_APL_PLIKI, 150, -1, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_URUCHOM, 0, C1_APL_NOTATKI, 150, C1_PLIKI_NAZWA, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_PLIKI_POKAZ, 0, 0, C1_PLIKI_NAZWA, 0, 0, 0), C1_KIER_OD_NADZORCY) &&
           zle(K(C1_KOM_PLIKI_POKAZ, 0, 150, 3, 0, 0, 0), C1_KIER_OD_NADZORCY));
}

/* 0.8.0 step 2 (ADR 0030): a file for an application, the file picker, default applications */
void otwieranie(void)
{
    const enum c1_kanal_kierunek DO = C1_KIER_DO_SKARBCA, OD = C1_KIER_OD_SKARBCA, NADZ = C1_KIER_DO_NADZORCY;
    const int UST_TEKST = C1_UST_OTWIERANIE + C1_TYP_TEKST - 1, UST_PNG = C1_UST_OTWIERANIE + C1_TYP_PNG - 1,
              UST_MP3 = C1_UST_OTWIERANIE + C1_TYP_MP3 - 1;
    EXPECT(ok(K(C1_KOM_DOK_OTWORZ, 100, C1_APL_NOTATKI, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_OTWORZ, 100, C1_APL_NOTATKI, 0, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_DOK_OTWORZ, 100, C1_APL_PLIKI, 0, 0, 0, 0), DO) && /* Pliki opens at a place (URUCHOM) */
           zle(K(C1_KOM_DOK_OTWORZ, 100, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_OTWORZ, 100, C1_APL_MAKS + 1, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_OTWORZ, C1_FOLDER_DOKUMENTY, C1_APL_NOTATKI, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_OTWORZ, 100, C1_APL_NOTATKI, 1, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 0, 0), DO) && ok(K(C1_KOM_DOK_WYBIERZ, 0, C1_TYPY_MAKS, 0, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DOK_WYBIERZ, 0, C1_TYPY_MAKS + 1, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_WYBIERZ, 0, -1, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_WYBIERZ, 100, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 0, 0), OD));
    /* 0.8.2 step 4: a family (Podgląd asks for "obrazy"), never with a type */
    EXPECT(ok(K(C1_KOM_DOK_WYBIERZ, 0, 0, C1_RODZINA_OBRAZY, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, C1_RODZINY_MAKS + 1, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_WYBIERZ, 0, C1_TYP_PNG, C1_RODZINA_OBRAZY, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, -1, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_WYBIERZ, 0, 0, 0, 0, 1, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_WYBRANO, 0, 0, 0, 0, 0, 0), DO) && ok(K(C1_KOM_DOK_WYBRANO, 100, 0, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_WYBRANO, 5, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_WYBRANO, 100, 0, 1, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DOK_WYBRANO, 100, 0, 0, 0, 0, 0), OD));
    EXPECT(ok(K(C1_KOM_DOK_WYBRANY, 100, 0, 0, 0, 0, 0), OD) && ok(K(C1_KOM_DOK_WYBRANY, 0, 0, 0, 0, 0, 0), OD) &&
           zle(K(C1_KOM_DOK_WYBRANY, 100, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_WYBRANY, 2, 0, 0, 0, 0, 0), OD));
    EXPECT(ok(K(C1_KOM_DOK_PROSBA, 0, C1_APL_NOTATKI, C1_TYP_TEKST, 0, 0, 0), OD) && ok(K(C1_KOM_DOK_PROSBA, 0, 1, 0, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_DOK_PROSBA, 0, 1, C1_TYPY_MAKS + 1, 0, 0, 0), OD) &&
           zle(K(C1_KOM_DOK_PROSBA, 1, 1, 0, 0, 0, 0), OD) && zle(K(C1_KOM_DOK_PROSBA, 0, 1, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_DOK_PROSBA, 0, C1_APL_PODGLAD, 0, C1_RODZINA_OBRAZY, 0, 0), OD) &&
           zle(K(C1_KOM_DOK_PROSBA, 0, C1_APL_PODGLAD, C1_TYP_PNG, C1_RODZINA_OBRAZY, 0, 0), OD) &&
           zle(K(C1_KOM_DOK_PROSBA, 0, C1_APL_PODGLAD, 0, C1_RODZINY_MAKS + 1, 0, 0), OD) &&
           zle(K(C1_KOM_DOK_PROSBA, 0, C1_APL_PODGLAD, 0, 0, 1, 0), OD));
    EXPECT(ok(K(C1_KOM_DOK_WYNIK, 100, C1_KOM_DOK_OTWORZ, C1_DOK_BLAD_PRAWA, 0, 0, 0), OD) &&
           ok(K(C1_KOM_DOK_WYNIK, 0, C1_KOM_DOK_WYBIERZ, C1_DOK_BLAD_CZEKA, 0, 0, 0), OD) &&
           ok(K(C1_KOM_DOK_WYNIK, 0, C1_KOM_DOK_WYBRANO, 0, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_DOK_WYNIK, 0, C1_KOM_DOK_WYBRANY, 0, 0, 0, 0), OD) && zle(K(C1_KOM_DOK_WYNIK, 0, 101, 0, 0, 0, 0), OD));
    EXPECT(ok(K(C1_KOM_DOK_NAZWA, 100, 5, 1, 0, 0, 0), DO) && zle(K(C1_KOM_DOK_NAZWA, 100, 5, 2, 0, 0, 0), DO));
    EXPECT(c1_kom_dok_prosba(C1_KOM_DOK_SPIS) && c1_kom_dok_prosba(C1_KOM_DOK_WYBRANO) && !c1_kom_dok_prosba(C1_KOM_DOK_LISTA) &&
           !c1_kom_dok_prosba(C1_KOM_DOK_WYBRANY) && !c1_kom_dok_prosba(C1_KOM_SKARB_CZYTAJ));
    /* skarbiec → nadzorca, nadzorca → an application / gui */
    EXPECT(ok(K(C1_KOM_SKARB_URUCHOM, 100, C1_APL_NOTATKI, 0, 0, 0, 0), NADZ) && ok(K(C1_KOM_SKARB_URUCHOM, 0, C1_APL_WYBOR, 0, 0, 0, 0), NADZ));
    EXPECT(zle(K(C1_KOM_SKARB_URUCHOM, 3, C1_APL_NOTATKI, 0, 0, 0, 0), NADZ) && zle(K(C1_KOM_SKARB_URUCHOM, 0, 0, 0, 0, 0, 0), NADZ) &&
           zle(K(C1_KOM_SKARB_URUCHOM, 0, C1_APL_WYBOR, 1, 0, 0, 0), NADZ) && zle(K(C1_KOM_SKARB_URUCHOM, 0, 1, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_PLIK_OTWORZ, 100, 0, 0, 0, 0, 0), C1_KIER_OD_NADZORCY) && zle(K(C1_KOM_PLIK_OTWORZ, 0, 0, 0, 0, 0, 0), C1_KIER_OD_NADZORCY) &&
           zle(K(C1_KOM_PLIK_OTWORZ, 100, 1, 0, 0, 0, 0), C1_KIER_OD_NADZORCY) && zle(K(C1_KOM_PLIK_OTWORZ, 100, 0, 0, 0, 0, 0), NADZ));
    EXPECT(ok(K(C1_KOM_POKAZ_APL, 0, C1_APL_NOTATKI, 0, 0, 0, 0), C1_KIER_OD_NADZORCY) &&
           zle(K(C1_KOM_POKAZ_APL, 0, 0, 0, 0, 0, 0), C1_KIER_OD_NADZORCY) &&
           zle(K(C1_KOM_POKAZ_APL, 1, C1_APL_NOTATKI, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(!c1_komunikat_z_deskryptorem(C1_KOM_DOK_OTWORZ, DO) && !c1_komunikat_z_deskryptorem(C1_KOM_DOK_WYBRANY, OD));
    /* the default application of a type: one that opens it */
    EXPECT(c1_ustawienie_poprawne(UST_TEKST, C1_APL_NOTATKI) && c1_ustawienie_poprawne(UST_TEKST, C1_APL_PLIKI) &&
           !c1_ustawienie_poprawne(UST_TEKST, C1_APL_ZEGAR) && !c1_ustawienie_poprawne(UST_TEKST, 0) &&
           c1_ustawienie_poprawne(UST_PNG, C1_APL_PLIKI) && !c1_ustawienie_poprawne(UST_PNG, C1_APL_NOTATKI));
    for (int t = 1; t <= C1_TYPY_MAKS; t++) /* ekran starts with these and sends them to every client */
        EXPECT(c1_ustawienie_poprawne(C1_UST_OTWIERANIE + t - 1, c1_dok_domyslna(t)));
    /* 0.28.5 (ADR 0104): the program of a zone as the default, and the set of the zones that take files */
    EXPECT(c1_ustawienie_poprawne(UST_TEKST, C1_PROGRAM_STREFY + C1_STREFA_LIBREOFFICE) &&
           !c1_ustawienie_poprawne(UST_TEKST, C1_PROGRAM_STREFY + C1_STREFA_DISCORD) &&
           c1_ustawienie_poprawne(UST_PNG, C1_PROGRAM_STREFY + C1_STREFA_LIBREOFFICE) &&
           !c1_ustawienie_poprawne(UST_MP3, C1_PROGRAM_STREFY + C1_STREFA_LIBREOFFICE) &&
           !c1_ustawienie_poprawne(UST_TEKST, C1_PROGRAM_STREFY) && !c1_ustawienie_poprawne(UST_TEKST, C1_STREFA_LIBREOFFICE));
    for (int nr = 1; nr <= C1_STREFY_MAKS; nr++)
        EXPECT(c1_ustawienie_poprawne(C1_UST_PROGRAMY, 1 << (nr - 1)) == c1_strefa_z_plikami(nr));
    EXPECT(c1_ustawienie_poprawne(C1_UST_PROGRAMY, 0) && !c1_ustawienie_poprawne(C1_UST_PROGRAMY, 1 << C1_STREFY_MAKS) &&
           !c1_ustawienie_poprawne(C1_UST_PROGRAMY, -1));
    EXPECT(!c1_strefa_z_plikami(C1_STREFA_PROBNA) && !c1_strefa_z_plikami(C1_STREFA_POBIERANIE) &&
           c1_strefa_z_plikami(C1_STREFA_DISCORD) && c1_strefa_z_plikami(C1_STREFA_LIBREOFFICE) &&
           c1_strefa_z_plikami(C1_STREFA_APLIKACJA_PROBNA)); /* 0.28.8: test-sklep.sh takes a file through its button */
}

/* 0.30.0 (ADR 0116): a file of a stick opened where it is — Pliki → nadzorca → czytnik and the application */
static void pendrive_plik(void)
{
    const enum c1_kanal_kierunek ON = C1_KIER_OD_NADZORCY, DN = C1_KIER_DO_NADZORCY;
    const int32_t WYSLIJ = C1_PS_TRYB_WYSLIJ, UPUSC = C1_PS_TRYB_UPUSC;
    EXPECT(ok(K(C1_KOM_PENDRIVE_PLIK, 100, 1, C1_APL_PODGLAD, 0, 0, 0), DN) &&
           ok(K(C1_KOM_PENDRIVE_PLIK, C1_PEN_ID_MAKS, 4, 0, 1, UPUSC, 0), DN) && ok(K(C1_KOM_PENDRIVE_PLIK, 100, 1, 0, C1_STREFY_MAKS, WYSLIJ, 0), DN));
    EXPECT(zle(K(C1_KOM_PENDRIVE_PLIK, 99, 1, C1_APL_PODGLAD, 0, 0, 0), DN) && zle(K(C1_KOM_PENDRIVE_PLIK, 0, 1, 1, 0, 0, 0), DN) &&
           zle(K(C1_KOM_PENDRIVE_PLIK, 100, 0, 1, 0, 0, 0), DN) && zle(K(C1_KOM_PENDRIVE_PLIK, 100, 5, 1, 0, 0, 0), DN) &&
           zle(K(C1_KOM_PENDRIVE_PLIK, 100, 1, C1_APL_MAKS + 1, 0, 0, 0), DN) && zle(K(C1_KOM_PENDRIVE_PLIK, 100, 1, 1, 1, 0, 0), DN) &&
           zle(K(C1_KOM_PENDRIVE_PLIK, 100, 1, 0, 0, 0, 0), DN) && zle(K(C1_KOM_PENDRIVE_PLIK, 100, 1, 0, C1_STREFY_MAKS + 1, 0, 0), DN) &&
           zle(K(C1_KOM_PENDRIVE_PLIK, 100, 1, 0, 1, UPUSC + 1, 0), DN) && zle(K(C1_KOM_PENDRIVE_PLIK, 100, 1, 1, 0, 0, 1), DN) &&
           zle(K(C1_KOM_PENDRIVE_PLIK, 100, 1, 1, 0, 0, 0), ON));
    EXPECT(ok(K(C1_KOM_PEN_KLIENT, 0, C1_APL_PLIKI, 0, 0, 0, 0), ON) && ok(K(C1_KOM_PEN_KLIENT, 0, 0, 0, 0, 0, 0), ON) &&
           ok(K(C1_KOM_PEN_KLIENT, 100, C1_APL_MUZYKA, 0, 0, 0, 0), ON));
    EXPECT(zle(K(C1_KOM_PEN_KLIENT, 0, C1_APL_MUZYKA, 0, 0, 0, 0), ON) && zle(K(C1_KOM_PEN_KLIENT, 100, C1_APL_PLIKI, 0, 0, 0, 0), ON) &&
           zle(K(C1_KOM_PEN_KLIENT, 100, 0, 0, 0, 0, 0), ON) && zle(K(C1_KOM_PEN_KLIENT, 7, C1_APL_MUZYKA, 0, 0, 0, 0), ON) &&
           zle(K(C1_KOM_PEN_KLIENT, 100, C1_APL_MAKS + 1, 0, 0, 0, 0), ON) && zle(K(C1_KOM_PEN_KLIENT, 0, 0, 0, 0, 0, 0), DN));
    EXPECT(ok(K(C1_KOM_PEN_KLIENCI, 0, 0, 1, 0, 0, 0), DN) && ok(K(C1_KOM_PEN_KLIENCI, 0, C1_PEN_KLIENTOW, 900, 0, 0, 0), DN) &&
           zle(K(C1_KOM_PEN_KLIENCI, 0, C1_PEN_KLIENTOW + 1, 1, 0, 0, 0), DN) && zle(K(C1_KOM_PEN_KLIENCI, 0, 0, 0, 0, 0, 0), DN) &&
           zle(K(C1_KOM_PEN_KLIENCI, 1, 0, 1, 0, 0, 0), DN) && zle(K(C1_KOM_PEN_KLIENCI, 0, 0, 1, 0, 0, 0), ON));
    EXPECT(ok(K(C1_KOM_PLIK_PENDRIVE, 100, 1, 0, 0, 0, 0), ON) && zle(K(C1_KOM_PLIK_PENDRIVE, 0, 1, 0, 0, 0, 0), ON) &&
           zle(K(C1_KOM_PLIK_PENDRIVE, 100, 0, 0, 0, 0, 0), ON) && zle(K(C1_KOM_PLIK_PENDRIVE, 100, 1, 1, 0, 0, 0), ON) &&
           zle(K(C1_KOM_PLIK_PENDRIVE, 100, 1, 0, 0, 0, 0), DN));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_PENDRIVE_PLIK, DN) && c1_komunikat_z_deskryptorem(C1_KOM_PEN_KLIENT, ON) &&
           c1_komunikat_z_deskryptorem(C1_KOM_PLIK_PENDRIVE, ON) && !c1_komunikat_z_deskryptorem(C1_KOM_PEN_KLIENCI, DN));
}

/* 0.8.0 step 3 (ADR 0031): the USB stick — nadzorca ↔ Pliki, Pliki ↔ czytnik */
void pendrive(void)
{
    const enum c1_kanal_kierunek DO = C1_KIER_DO_CZYTNIKA, OD = C1_KIER_OD_CZYTNIKA;
    const int32_t MB1 = (int32_t)C1_DOK_KAWALEK, L1 = C1_PEN_LISTA_NAGL + C1_PEN_WPIS_BAJTY;
    const enum c1_kanal_kierunek ON = C1_KIER_OD_NADZORCY, DN = C1_KIER_DO_NADZORCY;
    /* 0.30.0 (ADR 0116): up to C1_PENDRIVE_MAKS sticks, each with its number and size */
    EXPECT(ok(K(C1_KOM_PENDRIVE, 1, 1, 30517, 0, 0, 0), ON) && ok(K(C1_KOM_PENDRIVE, C1_PENDRIVE_MAKS, 0, 0, 0, 0, 0), ON));
    EXPECT(zle(K(C1_KOM_PENDRIVE, 0, 1, 1, 0, 0, 0), ON) && zle(K(C1_KOM_PENDRIVE, C1_PENDRIVE_MAKS + 1, 1, 1, 0, 0, 0), ON) &&
           zle(K(C1_KOM_PENDRIVE, 1, 2, 0, 0, 0, 0), ON) && zle(K(C1_KOM_PENDRIVE, 1, 1, -1, 0, 0, 0), ON) &&
           zle(K(C1_KOM_PENDRIVE, 1, 1, 5, 2, 0, 0), ON) && zle(K(C1_KOM_PENDRIVE, 1, 0, 0, 1, 0, 0), ON) &&
           ok(K(C1_KOM_PENDRIVE, 2, 1, 30436, 1, 0, 0), ON) && zle(K(C1_KOM_PENDRIVE, 1, 0, 5, 0, 0, 0), ON) && zle(K(C1_KOM_PENDRIVE, 1, 1, 0, 0, 0, 0), DN));
    EXPECT(ok(K(C1_KOM_PENDRIVE_OTWORZ, 2, 0, 0, 0, 0, 0), DN) && zle(K(C1_KOM_PENDRIVE_OTWORZ, 0, 0, 0, 0, 0, 0), DN) &&
           zle(K(C1_KOM_PENDRIVE_OTWORZ, 1, 1, 0, 0, 0, 0), DN) && zle(K(C1_KOM_PENDRIVE_OTWORZ, 1, 0, 0, 0, 0, 0), ON));
    EXPECT(ok(K(C1_KOM_PENDRIVE_KANAL, 4, 0, 0, 0, 0, 0), ON) && zle(K(C1_KOM_PENDRIVE_KANAL, 5, 0, 0, 0, 0, 0), ON) &&
           c1_komunikat_z_deskryptorem(C1_KOM_PENDRIVE_KANAL, ON) && !c1_komunikat_z_deskryptorem(C1_KOM_PENDRIVE_OTWORZ, DN));
    /* Pliki → czytnik */
    EXPECT(ok(K(C1_KOM_PEN_SPIS, 0, 0, 0, 0, 0, 0), DO) && ok(K(C1_KOM_PEN_SPIS, C1_PEN_ID_MAKS, 0, 0, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_PEN_SPIS, 107, 1024, 0, 0, 0, 0), DO) && ok(K(C1_KOM_PEN_SPIS, 107, C1_PEN_FOLDER_MAKS - 1, 0, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_PEN_SPIS, 107, C1_PEN_FOLDER_MAKS, 0, 0, 0, 0), DO) && zle(K(C1_KOM_PEN_SPIS, 107, -1, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_PEN_SPIS, 107, 0, 1, 0, 0, 0), DO)); /* 0.8.2: from entry a of the folder */
    EXPECT(zle(K(C1_KOM_PEN_SPIS, 0x80000000u, 0, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_PEN_SPIS, 0, 0, 0, 0, 0, 0), OD) && zle(K(C1_KOM_PEN_SPIS, 0, 0, 0, 0, 0, 0), C1_KIER_DO_SKARBCA));
    EXPECT(ok(K(C1_KOM_PEN_CZYTAJ, 105, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_PEN_CZYTAJ, 0, 0, 0, 0, 0, 0), DO));
    /* czytnik → Pliki */
    EXPECT(ok(K(C1_KOM_PEN_STAN, 0, 32, 0, 0, 0, 0), OD) && ok(K(C1_KOM_PEN_STAN, 0, 12, 0, 0, 0, 0), OD) &&
           ok(K(C1_KOM_PEN_STAN, 0, C1_WOL_EXFAT, 11, 0, 0, 0), OD) && ok(K(C1_KOM_PEN_STAN, 0, C1_WOL_NTFS, 127, 0, 0, 0), OD) &&
           zle(K(C1_KOM_PEN_STAN, 0, C1_WOL_NTFS, 128, 0, 0, 0), OD) && zle(K(C1_KOM_PEN_STAN, 0, 0, 5, 0, 0, 0), OD) &&
           ok(K(C1_KOM_PEN_STAN, 0, 0, C1_PEN_BLAD_FORMAT, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_PEN_STAN, 0, 24, 0, 0, 0, 0), OD) && zle(K(C1_KOM_PEN_STAN, 0, 0, 0, 0, 0, 0), OD) &&
           zle(K(C1_KOM_PEN_STAN, 0, 32, -30, 0, 0, 0), OD) && zle(K(C1_KOM_PEN_STAN, 0, 0, C1_PEN_BLAD_MIN - 1, 0, 0, 0), OD));
    EXPECT(ok(K(C1_KOM_PEN_LISTA, 0, C1_PEN_LISTA_NAGL, 0, 0, 0, 0), OD) && ok(K(C1_KOM_PEN_LISTA, 107, L1, 1, 1, 0, 0), OD) &&
           ok(K(C1_KOM_PEN_LISTA, 107, C1_PEN_LISTA_MAKS, C1_PEN_WPISOW, 0, 0, 0), OD) &&
           ok(K(C1_KOM_PEN_LISTA, 107, L1, 1, 0, 15 * C1_PEN_WPISOW, 0), OD));
    EXPECT(zle(K(C1_KOM_PEN_LISTA, 107, L1, 1, 0, C1_PEN_FOLDER_MAKS, 0), OD) && zle(K(C1_KOM_PEN_LISTA, 107, L1, 1, 0, -1, 0), OD) &&
           zle(K(C1_KOM_PEN_LISTA, 107, L1, 1, 0, 0, 1), OD));
    EXPECT(zle(K(C1_KOM_PEN_LISTA, 107, L1 + 1, 1, 0, 0, 0), OD) && zle(K(C1_KOM_PEN_LISTA, 107, L1, 1, 2, 0, 0), OD) &&
           zle(K(C1_KOM_PEN_LISTA, 107, C1_PEN_LISTA_MAKS + C1_PEN_WPIS_BAJTY, C1_PEN_WPISOW + 1, 0, 0, 0), OD));
    EXPECT(ok(K(C1_KOM_PEN_PLIK, 109, 127, MB1, 0, MB1, 0), OD) && ok(K(C1_KOM_PEN_PLIK, 109, 1, 0, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_PEN_PLIK, 109, 128, 5, 0, 5, 0), OD) && zle(K(C1_KOM_PEN_PLIK, 109, 0, 5, 0, 5, 0), OD) &&
           zle(K(C1_KOM_PEN_PLIK, 109, 5, MB1 + 1, 0, 2 * MB1, 0), OD) && zle(K(C1_KOM_PEN_PLIK, 0, 5, 5, 0, 5, 0), OD));
    /* 0.8.1 step 4: a file in pieces — the name only with piece 0, the size covers the piece, at most 4 GiB */
    EXPECT(ok(K(C1_KOM_PEN_PLIK, 109, 0, MB1, 7, 0, 1), OD) &&                 /* piece 7 of a 4 GiB file */
           ok(K(C1_KOM_PEN_PLIK, 109, 0, 1, 4095, 0, 1), OD) && ok(K(C1_KOM_PEN_CZYTAJ, 105, 4095, 0, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_PEN_PLIK, 109, 3, MB1, 7, 0, 1), OD) &&                /* a name with piece 7 */
           zle(K(C1_KOM_PEN_PLIK, 109, 0, MB1, 7, 7 * MB1, 0), OD) &&          /* the size ends before the piece */
           zle(K(C1_KOM_PEN_PLIK, 109, 0, 1, 7, 1, 1), OD) &&                  /* over 4 GiB */
           zle(K(C1_KOM_PEN_PLIK, 109, 0, 1, 4096, 0, 1), OD) && zle(K(C1_KOM_PEN_PLIK, 109, 0, 1, -1, 0, 1), OD) &&
           zle(K(C1_KOM_PEN_CZYTAJ, 105, 4096, 0, 0, 0, 0), DO) && zle(K(C1_KOM_PEN_CZYTAJ, 105, -1, 0, 0, 0, 0), DO) &&
           zle(K(C1_KOM_PEN_CZYTAJ, 105, 0, 1, 0, 0, 0), DO));
    EXPECT(ok(K(C1_KOM_PEN_WYNIK, 109, C1_KOM_PEN_CZYTAJ, C1_PEN_BLAD_DUZY, 0, 0, 0), OD) &&
           ok(K(C1_KOM_PEN_WYNIK, 0, C1_KOM_PEN_SPIS, C1_PEN_BLAD_BRAK, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_PEN_WYNIK, 109, C1_KOM_PEN_CZYTAJ, 0, 0, 0, 0), OD) && zle(K(C1_KOM_PEN_WYNIK, 109, C1_KOM_DOK_NOWY, -31, 0, 0, 0), OD));
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_PEN_LISTA, OD) && c1_komunikat_z_deskryptorem(C1_KOM_PEN_PLIK, OD) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_PEN_WYNIK, OD) && !c1_komunikat_z_deskryptorem(C1_KOM_PEN_SPIS, DO) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_PEN_PLIK, DO));
    /* the label: its memfd only when there is one */
    const struct c1_komunikat z = c1_komunikat_nowy(C1_KOM_PEN_STAN, 0, 32, 3, 0, 0, 0), bez = c1_komunikat_nowy(C1_KOM_PEN_STAN, 0, 32, 0, 0, 0, 0),
                              blad = c1_komunikat_nowy(C1_KOM_PEN_STAN, 0, 0, C1_PEN_BLAD_FORMAT, 0, 0, 0);
    EXPECT(c1_komunikat_z_deskryptorem(C1_KOM_PEN_STAN, OD) && c1_komunikat_ma_deskryptor(&z, OD) &&
           !c1_komunikat_ma_deskryptor(&bez, OD) && !c1_komunikat_ma_deskryptor(&blad, OD));
    pendrive_plik();
}

/* 0.8.0 step 4 (ADR 0032): the picture decoder — nadzorca ↔ Pliki, Pliki ↔ dekoder, Pliki → ekran (the wallpaper) */
void dekoder(void)
{
    const enum c1_kanal_kierunek DO = C1_KIER_DO_DEKODERA, OD = C1_KIER_OD_DEKODERA;
    const int32_t MB128 = (int32_t)C1_DEK_MAKS_BAJTY, MB1 = (int32_t)C1_DOK_KAWALEK, W = C1_DEK_MAKS_W, H = C1_DEK_MAKS_H;
    const int32_t OST = MB128 / MB1 - 1, MPX = C1_DEK_MPX_MAKS;
    EXPECT(ok(K(C1_KOM_DEKODER, 0, 0, 0, 0, 0, 0), C1_KIER_DO_NADZORCY) && zle(K(C1_KOM_DEKODER, 0, 1, 0, 0, 0, 0), C1_KIER_DO_NADZORCY) &&
           zle(K(C1_KOM_DEKODER, 0, 0, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(ok(K(C1_KOM_DEKODER_KANAL, 0, 0, 0, 0, 0, 0), C1_KIER_OD_NADZORCY) &&
           c1_komunikat_z_deskryptorem(C1_KOM_DEKODER_KANAL, C1_KIER_OD_NADZORCY) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_DEKODER, C1_KIER_DO_NADZORCY));
    /* a client → dekoder: a file of 1 B..128 MiB, the largest size wanted within the wallpaper's; no fd (0.8.2) */
    EXPECT(ok(K(C1_KOM_DEK_OBRAZ, 7, 1, 1, 1, 0, 0), DO) && ok(K(C1_KOM_DEK_OBRAZ, 0xffffffffu, MB128, W, H, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DEK_OBRAZ, 7, 0, 10, 10, 0, 0), DO) && zle(K(C1_KOM_DEK_OBRAZ, 7, MB128 + 1, 10, 10, 0, 0), DO) &&
           zle(K(C1_KOM_DEK_OBRAZ, 7, 10, W + 1, 10, 0, 0), DO) && zle(K(C1_KOM_DEK_OBRAZ, 7, 10, 10, H + 1, 0, 0), DO) &&
           zle(K(C1_KOM_DEK_OBRAZ, 7, 10, 0, 10, 0, 0), DO) && zle(K(C1_KOM_DEK_OBRAZ, 7, 10, 10, 10, 1, 0), DO) &&
           zle(K(C1_KOM_DEK_OBRAZ, 7, 10, 10, 10, 0, 0), OD));
    /* then its pieces: 1 B..1 MiB each, numbered within 128 MiB, with a memfd */
    EXPECT(ok(K(C1_KOM_DEK_KAWALEK, 7, 0, 1, 0, 0, 0), DO) && ok(K(C1_KOM_DEK_KAWALEK, 7, OST, MB1, 0, 0, 0), DO));
    EXPECT(zle(K(C1_KOM_DEK_KAWALEK, 7, OST + 1, MB1, 0, 0, 0), DO) && zle(K(C1_KOM_DEK_KAWALEK, 7, -1, 10, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DEK_KAWALEK, 7, 0, 0, 0, 0, 0), DO) && zle(K(C1_KOM_DEK_KAWALEK, 7, 0, MB1 + 1, 0, 0, 0), DO) &&
           zle(K(C1_KOM_DEK_KAWALEK, 7, 0, 10, 1, 0, 0), DO) && zle(K(C1_KOM_DEK_KAWALEK, 7, 0, 10, 0, 0, 0), OD));
    /* dekoder → Pliki */
    /* c, d (0.8.2 step 4): the photo's own size, never smaller than the picture given, at most C1_DEK_MAKS_PIKSELI */
    EXPECT(ok(K(C1_KOM_DEK_PIKSELE, 7, W, H, W, H, 0), OD) && ok(K(C1_KOM_DEK_PIKSELE, 7, 1, 1, 1, 1, 0), OD) &&
           ok(K(C1_KOM_DEK_PIKSELE, 7, 200, 150, 8000, 6000, 0), OD) &&
           ok(K(C1_KOM_DEK_PIKSELE, 7, 1, 1, (int32_t)C1_DEK_MAKS_PIKSELI, 1, 0), OD));
    EXPECT(zle(K(C1_KOM_DEK_PIKSELE, 7, W + 1, 1, W + 1, 1, 0), OD) && zle(K(C1_KOM_DEK_PIKSELE, 7, 1, 0, 1, 1, 0), OD) &&
           zle(K(C1_KOM_DEK_PIKSELE, 7, 1, 1, 0, 0, 0), OD) && zle(K(C1_KOM_DEK_PIKSELE, 7, 10, 10, 9, 10, 0), OD) &&
           zle(K(C1_KOM_DEK_PIKSELE, 7, 10, 10, 10, 9, 0), OD) && zle(K(C1_KOM_DEK_PIKSELE, 7, 1, 1, 10001, 10000, 0), OD) &&
           zle(K(C1_KOM_DEK_PIKSELE, 7, 1, 1, 1, 1, 1), OD) && zle(K(C1_KOM_DEK_PIKSELE, 7, 1, 1, 1, 1, 0), DO));
    EXPECT(ok(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_FORMAT, 0, 0, 0, 0), OD) && ok(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_MIN, 0, 0, 0, 0), OD));
    /* 0.30.0: only a part of the photo — inside its limits, never empty */
    EXPECT(ok(K(C1_KOM_DEK_CZESC, 7, 0, 0, 1, 1, 0), DO) && ok(K(C1_KOM_DEK_CZESC, 7, 11999, 7999, 10000, 10000, 0), DO));
    EXPECT(zle(K(C1_KOM_DEK_CZESC, 7, -1, 0, 1, 1, 0), DO) && zle(K(C1_KOM_DEK_CZESC, 7, 0, -1, 1, 1, 0), DO) &&
           zle(K(C1_KOM_DEK_CZESC, 7, 0, 0, 0, 1, 0), DO) && zle(K(C1_KOM_DEK_CZESC, 7, 0, 0, 1, 0, 0), DO) &&
           zle(K(C1_KOM_DEK_CZESC, 7, 0, 0, 10001, 10000, 0), DO) && zle(K(C1_KOM_DEK_CZESC, 7, 0, 0, 1, 1, 1), DO) &&
           zle(K(C1_KOM_DEK_CZESC, 7, 0, 0, 1, 1, 0), OD) && !c1_komunikat_z_deskryptorem(C1_KOM_DEK_CZESC, DO));
    /* too large: how many Mpx (0.8.2 step 3), only then */
    EXPECT(ok(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_DUZY, 101, 0, 0, 0), OD) && ok(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_DUZY, MPX, 0, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_DUZY, 0, 0, 0, 0), OD) && zle(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_DUZY, MPX + 1, 0, 0, 0), OD) &&
           zle(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_PAMIEC, 5, 0, 0, 0), OD) && zle(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_DUZY, 101, 1, 0, 0), OD));
    EXPECT(zle(K(C1_KOM_DEK_BLAD, 7, 0, 0, 0, 0, 0), OD) && zle(K(C1_KOM_DEK_BLAD, 7, C1_DEK_BLAD_MIN - 1, 0, 0, 0, 0), OD) &&
           zle(K(C1_KOM_DEK_BLAD, 7, C1_PEN_BLAD_FORMAT, 0, 0, 0, 0), OD) && zle(K(C1_KOM_DEK_BLAD, 7, -40, 1, 0, 0, 0), OD));
    EXPECT(!c1_komunikat_z_deskryptorem(C1_KOM_DEK_OBRAZ, DO) && c1_komunikat_z_deskryptorem(C1_KOM_DEK_KAWALEK, DO) &&
           c1_komunikat_z_deskryptorem(C1_KOM_DEK_PIKSELE, OD) &&
           !c1_komunikat_z_deskryptorem(C1_KOM_DEK_BLAD, OD));
    /* Pliki → ekran: the wallpaper photo; nobody may set "ekran keeps a photo" */
    EXPECT(ok(K(C1_KOM_TAPETA_ZDJECIE, 0, W, H, 0, 0, 0), C1_KIER_DO_EKRANU) &&
           c1_komunikat_z_deskryptorem(C1_KOM_TAPETA_ZDJECIE, C1_KIER_DO_EKRANU));
    EXPECT(zle(K(C1_KOM_TAPETA_ZDJECIE, 0, W + 1, H, 0, 0, 0), C1_KIER_DO_EKRANU) &&
           zle(K(C1_KOM_TAPETA_ZDJECIE, 1, 10, 10, 0, 0, 0), C1_KIER_DO_EKRANU) &&
           zle(K(C1_KOM_TAPETA_ZDJECIE, 0, 10, 10, 0, 0, 0), C1_KIER_OD_EKRANU));
    EXPECT(ok(K(C1_KOM_USTAW, 0, C1_UST_TAPETA, C1_TAPETA_ZDJECIE, 0, 0, 0), C1_KIER_DO_EKRANU) &&
           zle(K(C1_KOM_USTAW, 0, C1_UST_TAPETA, C1_TAPETY, 0, 0, 0), C1_KIER_DO_EKRANU) &&
           zle(K(C1_KOM_USTAW, 0, C1_UST_ZDJECIE, 1, 0, 0, 0), C1_KIER_DO_EKRANU) &&
           ok(K(C1_KOM_USTAWIENIE, 0, C1_UST_ZDJECIE, 1, 0, 0, 0), C1_KIER_OD_EKRANU) &&
           zle(K(C1_KOM_USTAWIENIE, 0, C1_UST_ZDJECIE, 2, 0, 0, 0), C1_KIER_OD_EKRANU));
}

/* 0.13.0 step 4 (ADR 0059): the report onto a USB stick from Ustawienia → Informacje (KANAL_AKTUALIZACJI) */
void raport(void)
{
    /* INST_START: no disk; NEGATIVE: with a disk, another mode without one, the other way */
    EXPECT(ok(K(C1_KOM_INST_START, 0, C1_INST_RAPORT, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_START, 1, C1_INST_RAPORT, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_START, 0, C1_INST_RAPORT, 1, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_START, 0, C1_INST_SIEC_STAN, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_START, 0, C1_INST_RAPORT, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    /* INST_WYNIK: c is its file 0..9; NEGATIVE: 10, a file with an error, another mode's c > 1 */
    EXPECT(ok(K(C1_KOM_INST_WYNIK, 0, 0, C1_INST_RAPORT, 9, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(ok(K(C1_KOM_INST_WYNIK, 0, C1_INST_BLAD_ZRODLO, C1_INST_RAPORT, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_WYNIK, 0, 0, C1_INST_RAPORT, 10, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_WYNIK, 0, C1_INST_BLAD_FAT, C1_INST_RAPORT, 3, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_WYNIK, 0, 0, C1_INST_AKTUALIZUJ, 2, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_WYNIK, 0, 0, C1_INST_SIEC_STAN, 0, 0, 0), C1_KIER_OD_NADZORCY));
}

/* 0.14.8 step 1 (ADR 0072): the map of the disks — the writing program's mode, the table and its segments to the window */
void mapa(void)
{
    /* INST_ZADANIE MAPA: c = the number of disks 1..8; NEGATIVE: none, too many */
    EXPECT(ok(K(C1_KOM_INST_ZADANIE, 0, C1_INST_MAPA, 512, 3, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_INST_ZADANIE, 0, C1_INST_MAPA, 512, 0, 0, 0), C1_KIER_STEROWANIE));
    EXPECT(zle(K(C1_KOM_INST_ZADANIE, 0, C1_INST_MAPA, 512, C1_INST_DYSKI_MAKS + 1, 0, 0), C1_KIER_STEROWANIE));
    /* INST_MAPA: GPT with segments and flags; NEGATIVE: segments or flags of a table without them, too many, a disk 0 */
    EXPECT(ok(K(C1_KOM_INST_MAPA, 1, C1_MAPA_GPT, 5, C1_MAPA_FL_KOPIA, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(ok(K(C1_KOM_INST_MAPA, 2, C1_MAPA_MBR, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_MAPA, 2, C1_MAPA_MBR, 1, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_MAPA, 2, C1_MAPA_USZKODZONA, 0, C1_MAPA_FL_KOPIA, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_MAPA, 1, C1_MAPA_GPT, C1_MAPA_CZESCI + 1, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_MAPA, 1, C1_MAPA_STAN_MAKS + 1, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_MAPA, 0, C1_MAPA_PUSTY, 0, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_MAPA, 1, C1_MAPA_GPT, 5, 0, 0, 0), C1_KIER_DO_NADZORCY));
    /* INST_CZESC: Windows with BitLocker, free space; NEGATIVE: BitLocker on another kind, free space with an entry, an
     * entry 0, a negative size, a kind past the table */
    EXPECT(ok(K(C1_KOM_INST_CZESC, 1, C1_CZ_WINDOWS, 117, 600, C1_CZ_FL_BITLOCKER, 3), C1_KIER_OD_NADZORCY));
    EXPECT(ok(K(C1_KOM_INST_CZESC, 1, C1_CZ_WOLNE, 717, 205, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_CZESC, 1, C1_CZ_DANE, 117, 600, C1_CZ_FL_BITLOCKER, 3), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_CZESC, 1, C1_CZ_WOLNE, 717, 205, 0, 4), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_CZESC, 1, C1_CZ_EFI, 1, 100, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_CZESC, 1, C1_CZ_EFI, 1, -1, 0, 1), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_CZESC, 1, C1_CZ_RODZAJ_MAKS + 1, 1, 100, 0, 1), C1_KIER_OD_NADZORCY));
    /* INST_WYNIK d: the boot entry after a finished install only; NEGATIVE: after an update, after an error, past BRAK */
    EXPECT(ok(K(C1_KOM_INST_WYNIK, 0, 0, C1_INST_INSTALUJ, 0, C1_WPIS_ZAPISANY, 0), C1_KIER_OD_NADZORCY));
    EXPECT(ok(K(C1_KOM_INST_WYNIK, 0, 0, C1_INST_INSTALUJ, 0, C1_WPIS_BRAK, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_WYNIK, 0, 0, C1_INST_AKTUALIZUJ, 0, C1_WPIS_ZAPISANY, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_WYNIK, 0, C1_INST_BLAD_ZAPIS, C1_INST_INSTALUJ, 0, C1_WPIS_BRAK, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_WYNIK, 0, 0, C1_INST_INSTALUJ, 0, C1_WPIS_BRAK + 1, 0), C1_KIER_OD_NADZORCY));
    /* C1_INST_BLAD_ODCZYT: USB read error accepted on INST_GOTOWE and INST_WYNIK; NEGATIVE: non-zero b, boot entry */
    EXPECT(ok(K(C1_KOM_INST_GOTOWE, 0, C1_INST_BLAD_ODCZYT, 0, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(ok(K(C1_KOM_INST_WYNIK, 0, C1_INST_BLAD_ODCZYT, C1_INST_INSTALUJ, 0, 0, 0), C1_KIER_OD_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_GOTOWE, 0, C1_INST_BLAD_ODCZYT, 1, 0, 0, 0), C1_KIER_DO_NADZORCY));
    EXPECT(zle(K(C1_KOM_INST_WYNIK, 0, C1_INST_BLAD_ODCZYT, C1_INST_INSTALUJ, 0, C1_WPIS_BRAK, 0), C1_KIER_OD_NADZORCY));
}
