/* C1 dekoder muzyki — one music file (MP3, FLAC, WAV, Ogg Vorbis) for Muzyka: its description or its samples (0.17.5,
 * ADR 0084; SPEC §7 "decoders", as the picture decoder: ADR 0032).
 *
 * A one-time process: nadzorca starts it on request of Muzyka (nadzorca/muzyka.c), with fd 3 = a new channel to Muzyka
 * (its sender checked: Muzyka's UID only). It takes one request (DEKM_UTWOR: the length of what follows, the job, the
 * file's type and the size of the whole file; then the file in pieces, DEKM_KAWALEK, each a sealed memfd as skarbiec gave
 * it) and answers:
 *   OPIS — DEKM_OPIS (the description from the headers and the tags of the first piece, and how many pieces it takes
 *          when a large cover stands before the rest) and ends;
 *   GRAJ — DEKM_OPIS (from the whole file), then the samples in parts (DEKM_PROBKI, float stereo at the file's own rate
 *          where C1 plays it, else 48 kHz; the first after 2 s of music) and ends after the last — Muzyka plays the first
 *          while the others are decoded;
 *   or DEKM_BLAD. Without the next message within 10 s it ends too; a closed channel ends it at once.
 * Trust boundary: the file is hostile (the decoders: dr_mp3, dr_flac, dr_wav, stb_vorbis — biblioteki.c; the tags and
 * headers: our tagi.c, opis.c, pure and fuzzed); Muzyka is trusted. Sandbox (KLATKA_DEKODER_MUZYKI): UID 112, no paths,
 * seccomp: base + memfd_create; no window, no skarbiec, no device; limits on memory and processor time (c1_muzyka.h).
 * Only the type, the rate, the length and the time reach the log — never a tag. Documentation:
 * docs/komponenty/dekoder_muzyki.md. */
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "dekoder_muzyki.h"
#include "c1_dokument.h"
#include "c1_kanal.h"
#include "c1_klatka.h"
#include "c1_komunikat.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_odbior.h"
#include "c1_teraz.h"
#include "c1_uslugi.h"

#define TAG "C1-DEKODER_MUZYKI"
#define FD_KLIENT 3
#define CZEKAM_MS 10000

static uint32_t obiekt; /* Muzyka's number for this file, sent back */

static int wyslij(struct c1_komunikat k, int fd)
{
    if (c1_kanal_wyslij(FD_KLIENT, &k, sizeof k, fd) == 0)
        return 0;
    c1_log(TAG, "wysłanie do Muzyki nieudane: %s", strerror(errno));
    return -1;
}

static void blad(int kod)
{
    wyslij(c1_komunikat_nowy(C1_KOM_DEKM_BLAD, obiekt, kod, 0, 0, 0, 0), -1);
}

/* The next message from Muzyka: 1 and *k (and *fd, if it carries one), or 0 (nothing usable came; logged). */
static int odbierz(struct c1_komunikat *k, int *fd)
{
    struct pollfd p = { FD_KLIENT, POLLIN, 0 };
    enum c1_odbior_wynik w;
    *fd = -1;
    if (poll(&p, 1, CZEKAM_MS) <= 0) {
        c1_log(TAG, "brak prośby od Muzyki — koniec");
        return 0;
    }
    w = c1_odbierz_komunikat(FD_KLIENT, C1_UID_MUZYKA, C1_KIER_DO_DEKODERA_MUZYKI, k, fd);
    if (w == C1_ODB_JEST)
        return 1;
    c1_log(TAG, w == C1_ODB_KONIEC ? "Muzyka zamknęła kanał — koniec" : "odrzucono komunikat od Muzyki");
    return 0;
}

/* The file of n bytes, piece after piece, into *dane: 0, or C1_MUZ_BLAD_* (logged). */
static int plik(size_t n, uint8_t **dane)
{
    size_t mam = 0;
    *dane = malloc(n);
    if (*dane == NULL)
        return C1_MUZ_BLAD_PAMIEC;
    while (mam < n) {
        struct c1_komunikat k;
        int fd, ok;
        size_t ile = n - mam < C1_DOK_KAWALEK ? n - mam : C1_DOK_KAWALEK;
        if (!odbierz(&k, &fd))
            return C1_MUZ_BLAD_USZKODZONY;
        ok = k.typ == C1_KOM_DEKM_KAWALEK && k.obiekt == obiekt && (size_t)k.a == mam / C1_DOK_KAWALEK &&
             (size_t)k.b == ile && fd >= 0 && c1_memfd_czytaj(fd, *dane + mam, ile) == 0;
        if (fd >= 0)
            close(fd);
        if (!ok) {
            c1_log(TAG, "odrzucono: kawałek %zu pliku nie taki, jak zapowiedziany", mam / C1_DOK_KAWALEK);
            return C1_MUZ_BLAD_USZKODZONY;
        }
        mam += ile;
    }
    return 0;
}

static int wyslij_opis(const struct c1_muz_opis *o, int kawalki)
{
    uint8_t b[C1_MUZ_OPIS_REKORD];
    int fd, r;
    c1_muz_opis_zapisz(o, b);
    fd = c1_memfd_z_danymi("c1-muzyka-opis", b, sizeof b);
    if (fd < 0)
        return -1;
    r = wyslij(c1_komunikat_nowy(C1_KOM_DEKM_OPIS, obiekt, C1_MUZ_OPIS_REKORD, kawalki, 0, 0, 0), fd);
    close(fd);
    return r;
}

static int wyslij_czesc(int fd, uint32_t ramki, uint32_t nr, int ostatnia, uint32_t hz)
{
    return wyslij(c1_komunikat_nowy(C1_KOM_DEKM_PROBKI, obiekt, (int32_t)ramki, (int32_t)nr, ostatnia, (int32_t)hz, 0), fd);
}

/* The job of a file of `typ`: its description (from `dane`, n of `calosc` bytes), then for GRAJ its samples. */
static int zadanie(int tryb, int typ, const uint8_t *dane, size_t n, uint64_t calosc)
{
    struct c1_muz_opis o;
    uint32_t hz = 0;
    int r = muz_opis_pliku(dane, n, calosc, typ, &o), kawalki;
    if (r != 0)
        return r;
    kawalki = tryb == C1_MUZ_TRYB_OPIS ? muz_opis_kawalki(dane, n, calosc, typ) : 0;
    if (wyslij_opis(&o, kawalki) != 0)
        return 0;
    if (kawalki != 0) {
        c1_log(TAG, "%s: opis za dużą okładką — potrzebne kawałki: %d", c1_typ_nazwa(typ), kawalki);
        return 0;
    }
    if (tryb == C1_MUZ_TRYB_OPIS) {
        c1_log(TAG, "%s: opis (%u Hz, %u s)", c1_typ_nazwa(typ), o.czestotliwosc, o.ms / 1000);
        return 0;
    }
    r = muz_graj(dane, n, typ, &hz, wyslij_czesc);
    if (r == 0)
        c1_log(TAG, "%s: %u Hz, bity: %d → %u Hz", c1_typ_nazwa(typ), o.czestotliwosc, o.bity, hz);
    return r;
}

int main(void)
{
    struct c1_komunikat k;
    uint8_t *dane = NULL;
    double t0;
    int fd, r;
    c1_klatka_w_usludze(TAG);
    if (!odbierz(&k, &fd))
        return 0;
    if (k.typ != C1_KOM_DEKM_UTWOR || fd >= 0) {
        if (fd >= 0)
            close(fd);
        c1_log(TAG, "odrzucono prośbę (nie DEKM_UTWOR)");
        return 0;
    }
    obiekt = k.obiekt;
    t0 = c1_teraz();
    r = plik((size_t)k.a, &dane);
    if (r == 0)
        r = zadanie(k.b, k.c, dane, (size_t)k.a, (uint64_t)k.d);
    free(dane);
    if (r != 0) {
        c1_log(TAG, "%s: nie da się odczytać (%d)", c1_typ_nazwa(k.c), r);
        blad(r);
        return 0;
    }
    c1_log(TAG, "gotowe (%.1f s)", c1_teraz() - t0);
    return 0;
}
