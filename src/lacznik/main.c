/* C1 lacznik — the zone's connector: reads what a page's connection asks for and what the DNS server answers (0.31.0, ADR 0124;
 * RYZYKA R84). Until 0.30 this code was a part of the VMM, the process that holds the guest's memory, KVM, the zone's disk and
 * its window — and both sides it reads are hostile: the zone, and anyone on the home network who can send a DNS answer.
 *
 * Started by nadzorca when the zone's VMM asks for it (STREFA_POLACZ c=C1_STREFA_LACZNIK), one for each zone, ends with the
 * channel to its VMM: fd 3. argv: the zone's number, the VMM's mode (the test of updates). The VMM gives it the window with the
 * first bytes of the connections (read only, c1_lacznik.h) and the socket to the DNS server, opened by nadzorca. It answers with
 * an address and a port, never opens a socket, never sees a byte of a page: those flow through the VMM, which asks nadzorca for
 * the connection (nadzorca checks the address against the home network, D3).
 * Trust boundary: the bytes in the window and the DNS answers are hostile. What a mistake here can do: ask for a wrong address —
 * the zone can do that by itself.
 * Sandbox: UID 600 + the zone's number, no paths, seccomp: base + getrandom; no card, no window, 8 MiB. The log: counts only.
 * Documentation: docs/komponenty/lacznik.md. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "c1_kanal.h"
#include "c1_klatka.h"
#include "c1_lacznik.h"
#include "c1_log.h"
#include "c1_odbior.h"
#include "c1_uslugi.h"
#include "rozmowa.h"

#define TAG "C1-LACZNIK"
#define FD_VMM 3

static const uint8_t *okno;
static unsigned long odrzucone;

void rozmowa_odpowiedz(const struct c1_komunikat *k)
{
    int r = c1_kanal_wyslij(FD_VMM, k, sizeof *k, -1);
    if (r != 0 && errno == EAGAIN) { /* a zone that opens and drops connections as fast as it can: its VMM reads on */
        struct pollfd p = { FD_VMM, POLLOUT, 0 };
        poll(&p, 1, 1000);
        r = c1_kanal_wyslij(FD_VMM, k, sizeof *k, -1);
    }
    if (r != 0 && errno != EPIPE && errno != ECONNRESET)
        c1_koniec(TAG, "kanał do VMM: %s", strerror(errno));
}

/* LACZNIK_OKNO: exactly the window's bytes, which cannot shrink (a shrunk window would end us with SIGBUS). */
static int przyjmij_okno(int fd)
{
    struct stat st;
    int pieczecie = fcntl(fd, F_GET_SEALS);
    void *m;
    if (okno != NULL || fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || (uint64_t)st.st_size != C1_LACZNIK_OKNO ||
        pieczecie < 0 || (pieczecie & (F_SEAL_SHRINK | F_SEAL_GROW)) != (F_SEAL_SHRINK | F_SEAL_GROW))
        return -1;
    m = mmap(NULL, C1_LACZNIK_OKNO, PROT_READ, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED)
        return -1;
    okno = m;
    return 0;
}

/* One message of the VMM; *fd becomes -1 when it is kept. 0, or -1: refused. */
static int obsluz(const struct c1_komunikat *k, int *fd)
{
    static uint8_t b[C1_LACZNIK_BAJTY];
    switch (k->typ) {
    case C1_KOM_LACZNIK_OKNO:
        return przyjmij_okno(*fd);
    case C1_KOM_LACZNIK_DNS:
        rozmowa_dns(*fd), *fd = -1;
        return 0;
    case C1_KOM_LACZNIK_BEZ_DNS:
        rozmowa_dns(-1);
        return 0;
    default: /* LACZNIK_BAJTY (the checks let no other type of C1_KIER_DO_LACZNIKA through) */
        if (okno == NULL)
            return -1;
        memcpy(b, okno + (size_t)(k->obiekt - 1) * C1_LACZNIK_BAJTY, (size_t)k->b); /* a copy: the window may change */
        rozmowa_bajty(k->obiekt, k->a, k->c, b, (size_t)k->b);
        return 0;
    }
}

/* The VMM's messages: 0, or -1 — it closed the channel. */
static int od_vmm(uid_t vmm)
{
    for (int i = 0; i < 64; i++) {
        struct c1_komunikat k;
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(FD_VMM, vmm, C1_KIER_DO_LACZNIKA, &k, &fd);
        if (w == C1_ODB_KONIEC)
            return -1;
        if (w == C1_ODB_PUSTO)
            return 0;
        if ((w != C1_ODB_JEST || obsluz(&k, &fd) != 0) && odrzucone++ % 100 == 0)
            c1_log(TAG, "odrzucono komunikat VMM (odrzuconych: %lu)", odrzucone);
        if (fd >= 0)
            close(fd); /* the window stays mapped */
    }
    return 0;
}

int main(int argc, char **argv)
{
    const struct c1_strefa_opis *z;
    int nr, tryb;
    c1_klatka_w_usludze(TAG);
    nr = argc > 1 ? atoi(argv[1]) : 0;
    tryb = argc > 2 ? atoi(argv[2]) : 0;
    z = c1_strefa(nr);
    if (z == NULL)
        c1_koniec(TAG, "zły numer strefy");
    rozmowa_start(z->zgody, tryb == C1_STREFA_TRYB_AKTUALIZACJA);
    c1_log(TAG, "strefa %d: gotowy", nr);
    for (;;) {
        struct pollfd p[2] = { { FD_VMM, POLLIN, 0 }, { rozmowa_dns_fd(), POLLIN, 0 } };
        if (poll(p, 2, rozmowa_czas()) < 0 && errno != EINTR)
            c1_koniec(TAG, "poll: %s", strerror(errno));
        if ((p[0].revents & (POLLIN | POLLHUP | POLLERR)) && od_vmm((uid_t)z->uid) != 0)
            break;
        if (p[1].fd >= 0 && p[1].fd == rozmowa_dns_fd() && (p[1].revents & (POLLIN | POLLERR)))
            rozmowa_dns_czytaj();
    }
    rozmowa_podsumowanie();
    c1_log(TAG, "strefa %d: koniec z VMM-em", nr);
    return 0;
}
