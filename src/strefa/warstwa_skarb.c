/* C1 strefa — the layer of an application from the Sklep, read from skarbiec (0.14.0 step 1b, ADR 0066 pkt 4, T4).
 * Its device is WARSTWA as the browser's layer (blk.c: the same id "c1-strefa-warstwa", read only — the guest lays it
 * over the base image the same way), but its bytes are not a file under dm-verity: they are pieces in skarbiec
 * (c1_ob_obrazu(m, i), C1_OBRAZ_KAWALEK each, written by nadzorca when the image was installed) and the VMM checks them
 * itself (drzewo.c), as dm-verity would:
 *   fd 11 (FD_WARSTWA) — a channel to skarbiec, the zone's profile the owner; skarbiec lets it read the image, never
 *                       write it (strefy_wolno);
 *   fd 12 (FD_LINIA_OBRAZU) — a sealed memfd with the image's line (c1_obraz_strefy.h: root hash, data blocks, bytes)
 *                       C1 vouches for (step 1b: the test core; step 2: the signed catalog of the Sklep) — never the
 *                       image's own word.
 * At the start (before the guest): the line installed with the image must be this line — else the application is not
 * installed (exit code C1_STREFA_BRAK_OBRAZU). Since 0.14.0 step 2b (ADR 0066 pkt 6) skarbiec may hold two images of the
 * application (the one it runs and a new one on its first start, c1_ob_obrazu): the VMM reads the place whose line is
 * the one from C1 — nadzorca picks the image by the line it gives; the whole tree is read and checked from the root
 * hash — a wrong one, or a piece missing: C1_STREFA_KONIEC_OBRAZ. While it runs: a piece is checked block by block when
 * it comes from skarbiec, before the guest gets any of it; a wrong block (or a piece skarbiec no longer has) ends the
 * machine with C1_STREFA_KONIEC_OBRAZ — nadzorca then deletes the image (sklep.c). A locked or failing vault is not a
 * wrong image: the guest gets an I/O error, the image stays.
 * Skarbiec answers in milliseconds to seconds, so the requests (blk_prosba.c) are done by a thread of their own, as
 * dane.c's. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include <linux/virtio_blk.h>

#include "blk_prosba.h"
#include "drzewo.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_obraz_strefy.h"
#include "c1_odbior.h"
#include "c1_teraz.h"
#include "strefa.h"

#define SEKTOR BLK_SEKTOR
#define CZEKAJ_S 30.0
#define PAMIEC 4 /* pieces in memory (4 MiB; the guest keeps what it read in its own cache) */

static struct {
    struct c1_obraz_strefy linia;
    struct drzewo d;
    uint8_t *wezly;
    uint32_t kawalki;            /* pieces of the whole image (data and tree) */
    uint32_t baza;               /* the object of piece 0 of its place (c1_ob_obrazu) */
    struct {
        int64_t nr;              /* -1: empty */
        uint64_t uzyte;
        uint8_t *dane;
    } m[PAMIEC];
    uint64_t zegar;
    int budzik;
    pthread_t watek;
    volatile int koniec;
    unsigned gen;
    struct mmio_urz *u;
    unsigned long wczytane, bledy;
} ws = { .budzik = -1 };

static uint8_t bufor[C1_OBRAZ_KAWALEK]; /* a piece of the tree (the start) */
static struct vq_lancuch lancuchy[VQ_MAKS];

int warstwa_skarb(void)
{
    return mz.opis->zrodlo == C1_OBRAZ_SKLEP;
}

/* The bytes of piece `nr`: C1_OBRAZ_KAWALEK, the last one what is left. */
static uint32_t dl_kawalka(uint32_t nr)
{
    uint64_t od = (uint64_t)nr * C1_OBRAZ_KAWALEK;
    return ws.linia.bajty - od < C1_OBRAZ_KAWALEK ? (uint32_t)(ws.linia.bajty - od) : C1_OBRAZ_KAWALEK;
}

/* Object `id` from skarbiec into buf (exactly `dl` bytes): 0; C1_SKARB_BRAK when skarbiec has no such object (or it
 * is another size: not what was installed); -1 for anything else (the vault locked, failing, its channel gone). */
static int czytaj_obiekt(uint32_t id, uint8_t *buf, uint32_t dl)
{
    struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_SKARB_CZYTAJ, id, 0, 0, 0, 0, 0);
    double koniec = c1_teraz() + CZEKAJ_S;
    int czekal = 0;
    if (c1_kanal_wyslij(FD_WARSTWA, &k, sizeof k, -1) != 0)
        return -1;
    for (;;) {
        struct pollfd p = { FD_WARSTWA, POLLIN, 0 };
        double zostalo = koniec - c1_teraz();
        enum c1_odbior_wynik w;
        int fd = -1;
        if (zostalo <= 0) {
            if (!skarb_dalej(&koniec, &czekal))
                return -1;
            continue;
        }
        if (skarb_przerwij() || (poll(&p, 1, zostalo > 1 ? 1000 : (int)(zostalo * 1000.0) + 1) < 0 && errno != EINTR))
            return -1;
        while ((w = c1_odbierz_komunikat(FD_WARSTWA, C1_UID_SKARBIEC, C1_KIER_OD_SKARBCA, &k, &fd)) != C1_ODB_PUSTO) {
            int r;
            if (w == C1_ODB_KONIEC)
                return -1;
            if (w != C1_ODB_JEST || k.obiekt != id) {
                if (fd >= 0)
                    close(fd), fd = -1;
                continue;
            }
            if (k.typ == C1_KOM_SKARB_WYNIK && k.a == C1_KOM_SKARB_CZYTAJ)
                return k.b == C1_SKARB_BRAK ? C1_SKARB_BRAK : -1;
            if (k.typ != C1_KOM_SKARB_DANE)
                continue;
            r = k.a == (int32_t)dl ? c1_memfd_czytaj(fd, buf, dl) : C1_SKARB_BRAK;
            close(fd);
            return r;
        }
    }
}

int warstwa_skarb_start(void)
{
    char t[160], s[160];
    ssize_t n = pread(FD_LINIA_OBRAZU, t, sizeof t, 0);
    uint64_t od, drzewo_bajty;
    unsigned m;
    int r = -1;
    if (n <= 0 || c1_memfd_sprawdz(FD_LINIA_OBRAZU, (size_t)n) != 0 || c1_obraz_strefy_czytaj(t, (size_t)n, &ws.linia) != 0 ||
        ws.linia.za != 0) {
        c1_log(TAG, "warstwa ze skarbca: brak linii obrazu od C1");
        return C1_STREFA_BRAK_OBRAZU;
    }
    /* the line installed with the image: this very line in one of the two places, or the application is not (or not
     * this version) installed */
    for (m = 0; m < C1_OBRAZ_MIEJSCA; m++) {
        r = czytaj_obiekt(c1_ob_obrazu(m, C1_OBRAZ_KAWALKI), (uint8_t *)s, (uint32_t)n);
        if (r == -1 || (r == 0 && memcmp(s, t, (size_t)n) == 0))
            break;
    }
    if (m == C1_OBRAZ_MIEJSCA || r != 0) {
        c1_log(TAG, "warstwa ze skarbca: %s", r == -1 ? "skarbiec nie odpowiada" : "aplikacja nie jest zainstalowana");
        return C1_STREFA_BRAK_OBRAZU;
    }
    ws.baza = c1_ob_obrazu(m, 0);
    ws.kawalki = (uint32_t)((ws.linia.bajty + C1_OBRAZ_KAWALEK - 1) / C1_OBRAZ_KAWALEK);
    drzewo_bajty = ws.linia.bajty - ws.linia.bloki * DRZEWO_BLOK;
    if (ws.kawalki > C1_OBRAZ_KAWALKI || drzewo_start(&ws.d, ws.linia.skrot, ws.linia.bloki) != 0 ||
        drzewo_bajty != ws.d.bloki_drzewa * DRZEWO_BLOK) {
        c1_log(TAG, "warstwa ze skarbca: drzewo skrótów nie pasuje do linii obrazu");
        return C1_STREFA_KONIEC_OBRAZ;
    }
    /* the whole tree into memory, piece by piece (it starts in the piece of the last data block) */
    ws.wezly = malloc(drzewo_bajty > 0 ? (size_t)drzewo_bajty : 1);
    if (ws.wezly == NULL)
        return C1_STREFA_KONIEC_BLAD;
    od = ws.linia.bloki * DRZEWO_BLOK;
    for (uint32_t k = (uint32_t)(od / C1_OBRAZ_KAWALEK); k < ws.kawalki; k++) {
        uint64_t p = (uint64_t)k * C1_OBRAZ_KAWALEK, z = p < od ? od - p : 0;
        if ((r = czytaj_obiekt(ws.baza + k, bufor, dl_kawalka(k))) != 0) {
            c1_log(TAG, "warstwa ze skarbca: kawałek %u drzewa %s", k, r == -1 ? "nieczytelny" : "brakuje go");
            return r == -1 ? C1_STREFA_KONIEC_BLAD : C1_STREFA_KONIEC_OBRAZ;
        }
        memcpy(ws.wezly + (p + z - od), bufor + z, dl_kawalka(k) - z);
    }
    if (drzewo_sprawdz(&ws.d, ws.wezly) != 0) {
        c1_log(TAG, "warstwa ze skarbca: drzewo skrótów niezgodne ze skrótem głównym");
        return C1_STREFA_KONIEC_OBRAZ;
    }
    for (int i = 0; i < PAMIEC; i++) {
        ws.m[i].nr = -1;
        if ((ws.m[i].dane = malloc(C1_OBRAZ_KAWALEK)) == NULL)
            return C1_STREFA_KONIEC_BLAD;
    }
    mz.warstwa_sektory = ws.linia.bloki * (DRZEWO_BLOK / SEKTOR);
    c1_log(TAG, "warstwa ze skarbca: %u kawałków, drzewo sprawdzone (%llu bloków danych, miejsce %u)", ws.kawalki,
           (unsigned long long)ws.linia.bloki, m);
    return 0;
}

/* Piece `nr` (holding data blocks) in memory, every data block in it checked: its bytes, or NULL (*zly: the image is
 * wrong — a block, or a piece skarbiec does not have). */
static const uint8_t *kawalek(uint32_t nr, int *zly)
{
    int wolne = 0, r;
    uint64_t pierwszy = (uint64_t)nr * (C1_OBRAZ_KAWALEK / DRZEWO_BLOK);
    for (int i = 0; i < PAMIEC; i++) {
        if (ws.m[i].nr == nr) {
            ws.m[i].uzyte = ++ws.zegar;
            return ws.m[i].dane;
        }
        if (ws.m[i].nr < 0 || (ws.m[wolne].nr >= 0 && ws.m[i].uzyte < ws.m[wolne].uzyte))
            wolne = i;
    }
    ws.m[wolne].nr = -1;
    if ((r = czytaj_obiekt(ws.baza + nr, ws.m[wolne].dane, dl_kawalka(nr))) != 0) {
        *zly = r == C1_SKARB_BRAK;
        return NULL;
    }
    for (uint64_t b = 0; b < C1_OBRAZ_KAWALEK / DRZEWO_BLOK && pierwszy + b < ws.linia.bloki; b++)
        if (drzewo_blok(&ws.d, pierwszy + b, ws.m[wolne].dane + b * DRZEWO_BLOK) != 0) {
            *zly = 1;
            return NULL;
        }
    ws.wczytane++;
    ws.m[wolne].nr = nr;
    ws.m[wolne].uzyte = ++ws.zegar;
    return ws.m[wolne].dane;
}

/* `dl` bytes from sector `sektor` of the layer's data into the chain. */
static int czytaj(void *ctx, const struct vq_lancuch *l, uint64_t sektor, uint64_t dl, const char **powod)
{
    uint64_t od = sektor * SEKTOR, zrobione = 0;
    (void)ctx;
    while (zrobione < dl) {
        uint32_t nr = (uint32_t)((od + zrobione) / C1_OBRAZ_KAWALEK), w = (uint32_t)((od + zrobione) % C1_OBRAZ_KAWALEK);
        uint64_t ile = C1_OBRAZ_KAWALEK - w < dl - zrobione ? C1_OBRAZ_KAWALEK - w : dl - zrobione;
        int zly = 0;
        const uint8_t *k = kawalek(nr, &zly);
        if (k == NULL && zly) {
            c1_log(TAG, "warstwa ze skarbca: blok obrazu niezgodny z drzewem — obraz do usunięcia");
            mz.obraz_zly = 1; /* nadzorca deletes the image */
            *powod = "obraz aplikacji w skarbcu niezgodny z drzewem skrótów";
            return BLK_KONIEC;
        }
        if (k == NULL) {
            ws.bledy++;
            return BLK_BLAD;
        }
        vq_zapisz(l, zrobione, k + w, ile);
        zrobione += ile;
    }
    return 0;
}

/* The chains the guest made available, done; 1: a full batch (maybe more), 0, or -1 when the machine ends. */
static int obsluz(void)
{
    const struct blk_dysk b = { .id = "c1-strefa-warstwa", .sektory = mz.warstwa_sektory, .czytaj = czytaj };
    uint32_t zapisane[VQ_MAKS];
    const char *powod = NULL;
    unsigned gen;
    int n = 0, w = 0;
    zamek_wez("warstwa ze skarbca: kolejka");
    gen = ws.gen;
    while (ws.u != NULL && mmio_dziala(ws.u, 0) && n < VQ_MAKS && (w = vq_wez(&ws.u->q[0], ws.u->pamiec, &lancuchy[n], &powod)) > 0)
        n++;
    zamek_oddaj();
    if (w < 0) {
        koniec(powod);
        return -1;
    }
    for (int i = 0; i < n; i++)
        if (blk_prosba(&b, &lancuchy[i], &zapisane[i], &powod) != 0) {
            koniec(powod);
            return -1;
        }
    zamek_wez("warstwa ze skarbca: wynik");
    if (gen == ws.gen && n > 0) {
        for (int i = 0; i < n; i++)
            vq_oddaj(&ws.u->q[0], ws.u->pamiec, lancuchy[i].glowa, zapisane[i]);
        mmio_uzyte(ws.u, 0);
    }
    zamek_oddaj();
    return n == VQ_MAKS ? 1 : 0;
}

static void *watek(void *arg)
{
    (void)arg;
    while (!ws.koniec) {
        struct pollfd p = { ws.budzik, POLLIN, 0 };
        uint64_t v;
        if (poll(&p, 1, 1000) > 0 && read(ws.budzik, &v, sizeof v) < 0)
            mz.nieznane++;
        while (!ws.koniec && obsluz() > 0)
            ;
    }
    return NULL;
}

static void obudz_watek(void)
{
    uint64_t jeden = 1;
    if (ws.budzik >= 0 && write(ws.budzik, &jeden, sizeof jeden) < 0)
        mz.nieznane++;
}

int warstwa_skarb_watek(void)
{
    ws.budzik = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    return ws.budzik >= 0 && pthread_create(&ws.watek, NULL, watek, NULL) == 0 ? 0 : -1;
}

int warstwa_skarb_budzik(void)
{
    return ws.budzik;
}

void warstwa_skarb_powiadom(struct mmio_urz *u)
{
    ws.u = u;
    obudz_watek();
}

void warstwa_skarb_reset(struct mmio_urz *u)
{
    ws.u = u;
    ws.gen++;
}

void warstwa_skarb_koniec(void)
{
    if (ws.budzik < 0)
        return;
    ws.koniec = 1;
    obudz_watek();
    pthread_join(ws.watek, NULL);
    c1_log(TAG, "warstwa ze skarbca: kawałki wczytane i sprawdzone %lu, błędy odczytu %lu", ws.wczytane, ws.bledy);
}
