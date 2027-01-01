/* C1 — host test of the user's files: a write in progress (0.8.1 step 4) and the parts of Ustawienia → Miejsce (0.8.5) (test_dokumenty.h). */
#define C1_TEST_CZESC
#include "test_dokumenty.h"
extern uint32_t nastepny; /* dokumenty.c: the number of the next new entry */

/* ---- a write in progress (0.8.1 step 4): pieces of 1 MiB through the channel, the entry after the last ---- */

static struct c1_komunikat kawalek_do(int typ, uint32_t obiekt, const uint8_t *b, size_t n, int32_t c, int32_t e, int *zm)
{
    int fd = -1, mfd = c1_memfd_z_danymi("t", b, n);
    struct c1_komunikat k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(typ, obiekt, (int32_t)n, c, 0, 0, e), mfd, zm, &fd);
    if (fd >= 0)
        close(fd);
    return k;
}

/* NOWY with "more follow": the name and the first piece in one memfd. */
static struct c1_komunikat nowy_w_toku(const char *nazwa, const uint8_t *b, size_t n, int dalej_, int *zm)
{
    static uint8_t buf[C1_DOK_NAZWA + C1_DOK_KAWALEK];
    size_t nl = strlen(nazwa);
    int fd = -1, mfd;
    struct c1_komunikat k;
    memcpy(buf, nazwa, nl);
    memcpy(buf + nl, b, n);
    mfd = c1_memfd_z_danymi("t", buf, nl + n);
    k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_NOWY, C1_FOLDER_WIDEO, C1_DOK_PLIK, (int32_t)nl, (int32_t)n,
                                                   C1_POCH_PENDRIVE, dalej_), mfd, zm, &fd);
    if (fd >= 0)
        close(fd);
    return k;
}

/* Reads file `id` piece by piece through the channel into `wy`; the bytes, or -1. */
static int64_t czytaj_kawalkami(uint32_t id, uint8_t *wy)
{
    uint64_t razem = 0;
    for (int32_t k = 0;; k++) {
        int zm, fd;
        struct c1_komunikat t = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, id, (int32_t)C1_DOK_KAWALEK, k, 0, 0, 0),
                                        -1, &zm, &fd);
        if (t.typ != C1_KOM_DOK_TRESC || t.b != k || fd < 0 || c1_memfd_czytaj(fd, wy + razem, (size_t)t.a) != 0)
            return -1;
        close(fd);
        razem += (uint64_t)t.a;
        if (razem >= c1_kom_u64(t.c, t.d))
            return (int64_t)razem;
    }
}

/* ZAPISZ that keeps the content as it was in Kosz (c=1), of the content the client knows (d; 0.28.5, ADR 0104). */
static struct c1_komunikat zapisz_z_kopia(uint32_t id, const uint8_t *b, size_t n, int dalej_, uint32_t gen, int *zm)
{
    int fd = -1, mfd = c1_memfd_z_danymi("t", b, n);
    return zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_ZAPISZ, id, (int32_t)n, dalej_, 1, (int32_t)gen, 0), mfd, zm, &fd);
}

/* File `id` (content `dane`, 3 pieces) saved again by a program in a zone: its old content is a file in Kosz. */
static void z_kopia(uint32_t id, const uint8_t *dane, uint64_t dl, uint8_t *wy)
{
    const uint32_t gen = dok_wpis(id)->generacja;
    static const uint8_t nowe[] = "nowa wersja";
    struct c1_komunikat k;
    int zm, fd, przed = obiektow(), wpisow = dok_ile();
    uint32_t kopia = nastepny, w_koszu = dok_w_koszu();
    k = zapisz_z_kopia(id, dane + 1, C1_DOK_KAWALEK, 1, gen, &zm);
    EXPECT(k.b == 0 && !zm && obiektow() == przed + 2 && dok_ile() == wpisow); /* a piece of each, no entry yet */
    k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_KONIEC, 0, 1, 0, 0, 0, 0), -1, &zm, &fd);
    EXPECT(k.b == 0 && obiektow() == przed && dok_ile() == wpisow); /* abandoned: neither is left */
    k = zapisz_z_kopia(id, dane + 1, C1_DOK_KAWALEK, 1, gen, &zm);
    dok_wczytaj(T0); /* a power cut in the middle: the same */
    EXPECT(obiektow() == przed && dok_ile() == wpisow && dok_wpis(id)->generacja == gen);
    dok_koniec_kanalu(kan[1]);
    kopia = nastepny;
    k = zapisz_z_kopia(id, nowe, sizeof nowe, 0, gen, &zm); /* one short piece: the rest of the copy at the end */
    EXPECT(k.b == 0 && zm && dok_ile() == wpisow + 1 && dok_w_koszu() == w_koszu + 1);
    EXPECT(dok_wpis(id)->generacja == gen + 1 && dok_wpis(id)->rozmiar == sizeof nowe && dok_wpis(id)->kosz == 0);
    EXPECT(czytaj_kawalkami(id, wy) == (int64_t)sizeof nowe && memcmp(wy, nowe, sizeof nowe) == 0);
    EXPECT(dok_wpis(kopia) != NULL && dok_wpis(kopia)->kosz != 0 && dok_wpis(kopia)->rozmiar == dl &&
           strcmp(dok_wpis(kopia)->nazwa, dok_wpis(id)->nazwa) == 0 && dok_wpis(kopia)->pochodzenie == dok_wpis(id)->pochodzenie);
    EXPECT(dok_przywroc(kopia, 0) == 0 && czytaj_kawalkami(kopia, wy) == (int64_t)dl && memcmp(wy, dane, dl) == 0);
    EXPECT(strcmp(dok_wpis(kopia)->nazwa, dok_wpis(id)->nazwa) != 0); /* back beside the new version: "film (2).mp4" */
    k = zapisz_z_kopia(id, nowe, sizeof nowe, 0, gen, &zm); /* NEGATIVE: the client knows an older content */
    EXPECT(k.b == C1_DOK_BLAD_ZMIENIONY && !zm && dok_wpis(id)->generacja == gen + 1 && dok_ile() == wpisow + 1);
    EXPECT(dok_do_kosza(kopia, T0) == 0);
}

void test_zapis_w_toku(void)
{
    const uint64_t dl = 2 * C1_DOK_KAWALEK + 12345;
    uint8_t *dane = malloc(dl), *wy = malloc(dl);
    struct c1_komunikat k;
    int zm, przed;
    uint32_t id;
    EXPECT(c1_kanal_utworz(kan) == 0);
    dok_wczytaj(T0);
    for (uint64_t i = 0; i < dl; i++)
        dane[i] = (uint8_t)(i * 13 + (i >> 9));
    dane[0] = 0, dane[1] = 0, dane[2] = 0, dane[3] = 0x18; /* not text, not a picture: "Plik" */
    przed = obiektow();
    k = nowy_w_toku("film.mp4", dane, C1_DOK_KAWALEK, 1, &zm);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.a == C1_KOM_DOK_NOWY && k.b == 0 && k.c == 0 && !zm); /* nothing to see yet */
    EXPECT(obiektow() == przed + 1); /* its first piece only, no entry */
    k = kawalek_do(C1_KOM_DOK_KAWALEK, 0, dane + C1_DOK_KAWALEK, C1_DOK_KAWALEK, 0, 0, &zm);
    EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.a == C1_KOM_DOK_KAWALEK && k.b == 0 && !zm);
    k = kawalek_do(C1_KOM_DOK_KAWALEK, 0, dane + 2 * C1_DOK_KAWALEK, 12345, 0, 0, &zm);
    EXPECT(k.b == 0);
    k = kawalek_do(C1_KOM_DOK_KAWALEK, 0, dane, 10, 0, 0, &zm); /* NEGATIVE: after a short piece no other may come */
    EXPECT(k.b == C1_DOK_BLAD_ZAPIS && obiektow() == przed); /* …and the whole write is abandoned */
    {   /* the same again, to the end */
        int fd;
        nowy_w_toku("film.mp4", dane, C1_DOK_KAWALEK, 1, &zm);
        kawalek_do(C1_KOM_DOK_KAWALEK, 0, dane + C1_DOK_KAWALEK, C1_DOK_KAWALEK, 0, 0, &zm);
        kawalek_do(C1_KOM_DOK_KAWALEK, 0, dane + 2 * C1_DOK_KAWALEK, 12345, 0, 0, &zm);
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_KONIEC, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
        id = (uint32_t)k.c;
        EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.a == C1_KOM_DOK_KONIEC && k.b == 0 && id >= C1_DOK_PIERWSZY && zm);
        EXPECT(dok_wpis(id) != NULL && dok_wpis(id)->rozmiar == dl && dok_wpis(id)->rodzic == C1_FOLDER_WIDEO &&
               dok_wpis(id)->typ == C1_TYP_INNY && dok_wpis(id)->pochodzenie == C1_POCH_PENDRIVE && obiektow() == przed + 4);
        EXPECT(czytaj_kawalkami(id, wy) == (int64_t)dl && memcmp(wy, dane, dl) == 0);
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_KONIEC, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_ZAPIS && !zm); /* NEGATIVE: no write in progress to end */
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, id, 100, 5, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.typ == C1_KOM_DOK_WYNIK && k.b == C1_MAG_ARG && fd < 0); /* NEGATIVE: past the end */
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_CZYTAJ, id, 100, 2, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.typ == C1_KOM_DOK_TRESC && k.a == 100 && k.b == 2 && fd >= 0); /* the start of the last piece */
        close(fd);
    }
    {   /* new content in pieces, the file goes to Kosz meanwhile: nothing changes, its pieces go */
        int fd;
        przed = obiektow();
        k = kawalek_do(C1_KOM_DOK_ZAPISZ, id, dane, C1_DOK_KAWALEK, 1, 0, &zm);
        EXPECT(k.b == 0 && obiektow() == przed + 1);
        EXPECT(dok_zapisz_tresc(id, &(struct dok_zrodlo){ czytaj_bufor, &(struct bufor){ dane, NULL, 5 }, 5 }, T0) ==
               C1_DOK_BLAD_ZAPIS); /* NEGATIVE: one new version at a time */
        EXPECT(dok_do_kosza(id, T0) == 0);
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_KONIEC, 0, 0, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == C1_DOK_BLAD_MIEJSCE && obiektow() == przed && dok_wpis(id)->rozmiar == dl);
        EXPECT(dok_przywroc(id, 0) == 0);
        /* abandoned by the client, and by a closed channel */
        k = kawalek_do(C1_KOM_DOK_ZAPISZ, id, dane, C1_DOK_KAWALEK, 1, 0, &zm);
        k = zapytaj(C1_PROFIL_PLIKI, c1_komunikat_nowy(C1_KOM_DOK_KONIEC, 0, 1, 0, 0, 0, 0), -1, &zm, &fd);
        EXPECT(k.b == 0 && !zm && obiektow() == przed && dok_wpis(id)->generacja == 1);
        k = kawalek_do(C1_KOM_DOK_ZAPISZ, id, dane, C1_DOK_KAWALEK, 1, 0, &zm);
        k = nowy_w_toku("drugi.mp4", dane, C1_DOK_KAWALEK, 1, &zm);
        EXPECT(k.b == C1_DOK_BLAD_ZAPIS); /* NEGATIVE: one write in progress per channel */
        dok_koniec_kanalu(kan[1]);
        EXPECT(obiektow() == przed && dok_wpis(id)->generacja == 1);
    }
    {   /* a power cut in the middle: the pieces of a new file and of new content go at the next start */
        nowy_w_toku("przerwany.mp4", dane, C1_DOK_KAWALEK, 1, &zm);
        kawalek_do(C1_KOM_DOK_ZAPISZ, id, dane, C1_DOK_KAWALEK, 1, 0, &zm); /* refused: the channel has one already */
        EXPECT(obiektow() == przed + 1);
        dok_koniec_kanalu(kan[1]); /* (only to forget it here: the start below is what is tested) */
        nowy_w_toku("przerwany.mp4", dane, C1_DOK_KAWALEK, 1, &zm);
        EXPECT(obiektow() == przed + 1);
        dok_wczytaj(T0 + 1);
        EXPECT(obiektow() == przed && dok_wpis(id) != NULL && czytaj_kawalkami(id, wy) == (int64_t)dl);
    }
    z_kopia(id, dane, dl, wy);
    {   /* at most C1_DOK_KAWALKI_MAKS pieces: 4 GiB */
        struct dok_zapis z;
        EXPECT(dok_zapis_tresci(&z, id) == 0);
        z.kawalkow = C1_DOK_KAWALKI_MAKS;
        z.pelny = 1;
        EXPECT(dok_zapis_kawalek(&z, dane, 1) == C1_DOK_BLAD_ZAPIS);
        z.kawalkow = 0;
        dok_zapis_porzuc(&z);
    }
    close(kan[0]);
    close(kan[1]);
    free(dane);
    free(wy);
}

/* Ustawienia → Miejsce (0.8.5 step 3, D2): files count in the standard folder they are in (also inside folders of the
 * user), everything in Kosz (also inside a folder in Kosz) in Kosz; folders count nothing; the reserve as it is. */
void test_podzial(void)
{
    uint64_t b0[C1_CZESCI_MAKS + 1], b[C1_CZESCI_MAKS + 1];
    uint32_t p0[C1_CZESCI_MAKS + 1], p[C1_CZESCI_MAKS + 1];
    static uint8_t dane[5000];
    uint32_t album, wew, kosz_f, w_koszu;
    dok_wczytaj(T0);
    dok_podzial(b0, p0);
    album = nowy(C1_FOLDER_OBRAZY, C1_DOK_FOLDER, "Album podziału", NULL, 0, T0);
    wew = nowy(album, C1_DOK_FOLDER, "Wakacje", NULL, 0, T0);
    EXPECT(nowy(album, C1_DOK_PLIK, "a.jpg", dane, 1000, T0) && nowy(wew, C1_DOK_PLIK, "b.jpg", dane, 5000, T0) &&
           nowy(C1_FOLDER_OBRAZY, C1_DOK_PLIK, "c.png", dane, 24, T0));
    EXPECT(nowy(C1_FOLDER_POBRANE, C1_DOK_PLIK, "d.zip", dane, 300, T0) && nowy(C1_FOLDER_PULPIT, C1_DOK_PLIK, "e", NULL, 0, T0));
    kosz_f = nowy(C1_FOLDER_DOKUMENTY, C1_DOK_FOLDER, "Stare podziału", NULL, 0, T0);
    EXPECT(nowy(kosz_f, C1_DOK_PLIK, "f.txt", dane, 70, T0) != 0);
    w_koszu = nowy(C1_FOLDER_WIDEO, C1_DOK_PLIK, "g.mp4", dane, 2000, T0);
    EXPECT(dok_do_kosza(kosz_f, T0) == 0 && dok_do_kosza(w_koszu, T0) == 0);
    dok_podzial(b, p);
    EXPECT(b[C1_FOLDER_OBRAZY] - b0[C1_FOLDER_OBRAZY] == 6024 && p[C1_FOLDER_OBRAZY] - p0[C1_FOLDER_OBRAZY] == 3);
    EXPECT(b[C1_FOLDER_POBRANE] - b0[C1_FOLDER_POBRANE] == 300 && p[C1_FOLDER_POBRANE] - p0[C1_FOLDER_POBRANE] == 1);
    EXPECT(b[C1_FOLDER_PULPIT] == b0[C1_FOLDER_PULPIT] && p[C1_FOLDER_PULPIT] - p0[C1_FOLDER_PULPIT] == 1); /* empty file */
    EXPECT(b[C1_CZESC_KOSZ] - b0[C1_CZESC_KOSZ] == 2070 && p[C1_CZESC_KOSZ] - p0[C1_CZESC_KOSZ] == 2);
    EXPECT(b[C1_FOLDER_WIDEO] == b0[C1_FOLDER_WIDEO] && b[C1_FOLDER_DOKUMENTY] == b0[C1_FOLDER_DOKUMENTY]);
    EXPECT(b[C1_CZESC_ZAPAS] == dok_rezerwa() && p[C1_CZESC_ZAPAS] == 0 && b[0] == 0 && p[0] == 0);
    /* back from Kosz: in its folder again */
    EXPECT(dok_przywroc(w_koszu, 0) == 0);
    dok_podzial(b, p);
    EXPECT(b[C1_FOLDER_WIDEO] - b0[C1_FOLDER_WIDEO] == 2000 && b[C1_CZESC_KOSZ] - b0[C1_CZESC_KOSZ] == 70);
    /* the channel (skarbiec's miejsce.c): Ustawienia get every part, valid, in order; anyone else nothing */
    {
        int k[2], n = 0, ok = 1, prof[] = { C1_PROFIL_PLIKI, C1_PROFIL_NOTATKI, C1_PROFIL_PODGLAD, C1_PROFIL_GUI };
        struct c1_odebrane o;
        struct c1_komunikat m;
        EXPECT(c1_kanal_utworz(k) == 0);
        for (size_t i = 0; i < sizeof prof / sizeof prof[0]; i++)
            EXPECT(miejsce_podzial(k[1], prof[i]) == C1_MAG_ARG);
        EXPECT(c1_kanal_odbierz(k[0], &o) == C1_KANAL_PUSTO); /* NEGATYWNY: no numbers without the right */
        EXPECT(miejsce_podzial(k[1], C1_PROFIL_USTAWIENIA) == C1_MAG_OK);
        while (c1_kanal_odbierz(k[0], &o) == C1_KANAL_KOMUNIKAT) {
            ok &= c1_komunikat_sprawdz(o.dane, o.dlugosc, C1_KIER_OD_SKARBCA, &m) == 0 && m.typ == C1_KOM_SKARB_CZESC &&
                  (int)m.obiekt == ++n;
            ok &= m.obiekt != C1_FOLDER_OBRAZY || m.a == (int32_t)((b[C1_FOLDER_OBRAZY] + 1023) >> 10);
        }
        EXPECT(ok && n == C1_CZESCI_MAKS);
        close(k[0]);
        close(k[1]);
    }
}
