/* C1 dekoder — turns one picture file (PNG, JPEG, GIF, BMP, WebP), or the preview a document keeps in itself (dokument.h),
 * into pixels for a client (0.8.0 step 4, ADR 0032;
 * SPEC §7 "decoders"; clients and pieces: 0.8.2 step 3).
 *
 * A one-time process: nadzorca starts it on request of a client (its table in nadzorca/dekoder.c: Pliki), with fd 3 = a
 * new channel to that client and the client's application number as the only argument (its sender checked: that
 * application's UID only). It takes one request (DEK_OBRAZ: the length of the file and the largest size wanted, then
 * the file in pieces, DEK_KAWALEK, each a sealed memfd as skarbiec gave it), answers once (DEK_PIKSELE: the picture in a
 * sealed memfd, or DEK_BLAD) and ends — a file that took it over reaches nothing else, not even the next picture.
 * Without the next message within 10 s it ends too.
 * Trust boundary: the file is hostile (decoding: Wuffs, memory-safe by construction — wuffs.c; the rest: obraz.c);
 * the client is trusted. Sandbox: UID 107, no paths (Landlock), seccomp: base + memfd_create; no window, no skarbiec,
 * no device; limits on memory and processor time (c1_dekoder.h, nadzorca/profile.c). Only the kind of file, the size
 * of the picture and the time reach the log — never the content. Documentation: docs/komponenty/dekoder.md. */
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "c1_dokument.h"
#include "c1_kanal.h"
#include "c1_klatka.h"
#include "c1_komunikat.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_odbior.h"
#include "c1_teraz.h"
#include "c1_uslugi.h"
#include "obraz.h"

#define TAG "C1-DEKODER"
#define FD_KLIENT 3
#define CZEKAM_MS 10000

static uid_t klient; /* the UID of the application we decode for */

static void wyslij(struct c1_komunikat k, int fd)
{
    if (c1_kanal_wyslij(FD_KLIENT, &k, sizeof k, fd) != 0)
        c1_log(TAG, "wysłanie do klienta nieudane: %s", strerror(errno));
}

static void blad(uint32_t obiekt, int kod, int32_t mpx)
{
    wyslij(c1_komunikat_nowy(C1_KOM_DEK_BLAD, obiekt, kod, kod == C1_DEK_BLAD_DUZY ? mpx : 0, 0, 0, 0), -1);
}

/* The next message from the client: 1 and *k (and *fd, if it carries one), or 0 (nothing usable came; logged). */
static int odbierz(struct c1_komunikat *k, int *fd)
{
    struct pollfd p = { FD_KLIENT, POLLIN, 0 };
    enum c1_odbior_wynik w;
    *fd = -1;
    if (poll(&p, 1, CZEKAM_MS) <= 0) {
        c1_log(TAG, "brak prośby od klienta — koniec");
        return 0;
    }
    w = c1_odbierz_komunikat(FD_KLIENT, klient, C1_KIER_DO_DEKODERA, k, fd);
    if (w == C1_ODB_JEST)
        return 1;
    c1_log(TAG, w == C1_ODB_KONIEC ? "klient zamknął kanał — koniec" : "odrzucono komunikat od klienta");
    return 0;
}

/* The file of n bytes, piece after piece, into *dane; before the first one the part of the photo wanted, if not all of it, into
 * *cz: 0, or C1_DEK_BLAD_* (logged). */
static int plik(uint32_t obiekt, size_t n, uint8_t **dane, struct obraz_czesc *cz)
{
    size_t mam = 0;
    *dane = malloc(n);
    if (*dane == NULL)
        return C1_DEK_BLAD_PAMIEC;
    while (mam < n) {
        struct c1_komunikat k;
        int fd, ok;
        size_t ile = n - mam < C1_DOK_KAWALEK ? n - mam : C1_DOK_KAWALEK;
        if (!odbierz(&k, &fd))
            return C1_DEK_BLAD_USZKODZONY;
        if (k.typ == C1_KOM_DEK_CZESC && k.obiekt == obiekt && mam == 0 && cz->w == 0) {
            *cz = (struct obraz_czesc){ (uint32_t)k.a, (uint32_t)k.b, (uint32_t)k.c, (uint32_t)k.d };
            continue;
        }
        ok = k.typ == C1_KOM_DEK_KAWALEK && k.obiekt == obiekt && (size_t)k.a == mam / C1_DOK_KAWALEK &&
             (size_t)k.b == ile && fd >= 0 && c1_memfd_czytaj(fd, *dane + mam, ile) == 0;
        if (fd >= 0)
            close(fd);
        if (!ok) {
            c1_log(TAG, "odrzucono: kawałek %zu pliku nie taki, jak zapowiedziany", mam / C1_DOK_KAWALEK);
            return C1_DEK_BLAD_USZKODZONY;
        }
        mam += ile;
    }
    return 0;
}

/* Our client from the argument nadzorca gave: 0, or -1 (logged). */
static int klient_z(int argc, char **argv)
{
    char *koniec;
    long apl = argc == 2 ? strtol(argv[1], &koniec, 10) : 0;
    if (argc != 2 || *koniec != '\0' || apl < 1 || apl > C1_APL_MAKS) {
        c1_log(TAG, "brak klienta od nadzorcy — koniec");
        return -1;
    }
    klient = (uid_t)c1_apl_uid((int)apl);
    return 0;
}

int main(int argc, char **argv)
{
    struct c1_komunikat k;
    struct obraz o = { NULL, 0, 0, 0, 0 };
    struct obraz_czesc cz = { 0, 0, 0, 0 };
    uint8_t *dane = NULL;
    double t0;
    int fd, r, typ = 0;
    c1_klatka_w_usludze(TAG);
    if (klient_z(argc, argv) != 0 || !odbierz(&k, &fd))
        return 0;
    if (k.typ != C1_KOM_DEK_OBRAZ || fd >= 0) {
        c1_log(TAG, "odrzucono prośbę (nie DEK_OBRAZ)");
        return 0;
    }
    t0 = c1_teraz();
    r = plik(k.obiekt, (size_t)k.a, &dane, &cz);
    if (r == 0) {
        typ = c1_dok_typ(dane, (size_t)k.a, (size_t)k.a);
        r = obraz_przygotuj(dane, (size_t)k.a, (uint32_t)k.b, (uint32_t)k.c, cz, &o);
    }
    free(dane);
    if (r != 0) {
        uint64_t mpx = ((uint64_t)o.w * o.h + 999999) / 1000000;
        c1_log(TAG, "%s: nie da się odczytać (%d; w pliku %ux%u)", typ ? c1_typ_nazwa(typ) : "Plik", r, o.w, o.h);
        blad(k.obiekt, r, (int32_t)(mpx < C1_DEK_MPX_MAKS ? mpx : C1_DEK_MPX_MAKS));
        return 0;
    }
    fd = c1_memfd_z_danymi("c1-obraz", o.px, (size_t)o.w * o.h * 4);
    if (fd < 0) {
        c1_log(TAG, "memfd: %s", strerror(errno));
        blad(k.obiekt, C1_DEK_BLAD_PAMIEC, 0);
        return 1;
    }
    wyslij(c1_komunikat_nowy(C1_KOM_DEK_PIKSELE, k.obiekt, (int32_t)o.w, (int32_t)o.h, (int32_t)o.zw, (int32_t)o.zh, 0), fd);
    c1_log(TAG, "%s → %ux%u%s (%.1f s)", c1_typ_nazwa(typ), o.w, o.h, cz.w > 0 ? " (część)" : "", c1_teraz() - t0);
    close(fd);
    free(o.px);
    return 0;
}
