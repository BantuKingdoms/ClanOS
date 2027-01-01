/* C1 bluetooth — the sound of C1 for headphones: the sound service writes what it mixed into our ring, a period every 21 ms
 * while something plays (DZWIEK_OTWORZ b = WYJSCIE); here it becomes frames of SBC. Never a sample in the log. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "c1_dzwiek.h"
#include "c1_kanal.h"
#include "c1_log.h"
#include "c1_memfd.h"
#include "c1_odbior.h"
#include "c1_teraz.h"
#include "sbc.h"
#include "usluga.h"

#define CISZA_S 1.5 /* nothing to play for this long: the radio rests */

static int kanal = -1, chce, otwarty;
static const float *pierscien;
static uint32_t czytane;    /* frames read of the ring (modulo 2^32) */
static double ostatni;      /* when the last period came, 0: silence */
static struct sbc koder;
static uint8_t pakiet[15 * SBC_RAMKA_MAKS];
static size_t pakiet_n;
static int pakiet_ramki;
static float reszta[SBC_PROBKI * C1_DZW_KANALY]; /* less than a frame of SBC */
static int reszta_n;

static void cisza(void)
{
    if (ostatni > 0)
        a2dp_dzwiek(0);
    ostatni = 0;
    pakiet_n = 0;
    pakiet_ramki = reszta_n = 0;
}

static void zamknij(void)
{
    if (otwarty && kanal >= 0) {
        struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_DZWIEK_ZAMKNIJ, 0, C1_DZW_OD_RAZU, C1_DZW_KIER_WYJSCIE, 0, 0, 0);
        (void)c1_kanal_wyslij(kanal, &k, sizeof k, -1);
    }
    if (pierscien != NULL)
        munmap((void *)(uintptr_t)pierscien, C1_DZW_PIERSCIEN * C1_DZW_RAMKA_MAKS);
    pierscien = NULL;
    otwarty = 0;
    cisza();
}

/* Our ring to the sound service: from now its output is these headphones. */
static void otworz(void)
{
    const size_t n = C1_DZW_PIERSCIEN * C1_DZW_RAMKA_MAKS;
    struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_DZWIEK_OTWORZ, 0, C1_DZW_FORMAT_F32, C1_DZW_KIER_WYJSCIE, 0, 0, 0);
    void *m = MAP_FAILED;
    int fd;
    if (otwarty || !chce || kanal < 0)
        return;
    fd = c1_memfd_nowy("c1-glosnik");
    if (fd >= 0 && ftruncate(fd, (off_t)n) == 0 && fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW) == 0)
        m = mmap(NULL, n, PROT_READ, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED || c1_kanal_wyslij(kanal, &k, sizeof k, fd) != 0) {
        c1_log(TAG, "pierścień dźwięku: %s", strerror(errno));
        if (m != MAP_FAILED)
            munmap(m, n);
    } else {
        pierscien = m;
        otwarty = 1;
        czytane = 0;
        sbc_start(&koder, a2dp_pula());
    }
    if (fd >= 0)
        close(fd);
}

void glosnik_kanal(int fd)
{
    if (kanal >= 0) {
        zamknij();
        close(kanal);
    }
    kanal = fd;
    otworz();
}

void glosnik_wlacz(int wlacz)
{
    chce = wlacz;
    if (wlacz)
        otworz();
    else
        zamknij();
}

/* A frame of SBC more; a full packet goes out. */
static void ramka(const float *lr)
{
    int miejsce = a2dp_miejsce();
    if (miejsce == 0) { /* the headphones are just waking up: this sound is over before they are ready */
        pakiet_n = 0;
        pakiet_ramki = 0;
        return;
    }
    pakiet_n += sbc_koduj(&koder, lr, pakiet + pakiet_n);
    if (++pakiet_ramki < miejsce)
        return;
    a2dp_pakiet(pakiet, pakiet_n, pakiet_ramki);
    pakiet_n = 0;
    pakiet_ramki = 0;
}

/* `n` new frames in the ring: copied out (the service writes on), in pieces of a frame of SBC. */
static void okres(uint32_t n)
{
    if (ostatni <= 0)
        a2dp_dzwiek(1);
    ostatni = c1_teraz();
    for (; n > 0; n--, czytane++) {
        const float *z = pierscien + (size_t)(czytane % C1_DZW_PIERSCIEN) * C1_DZW_KANALY;
        reszta[2 * reszta_n] = z[0];
        reszta[2 * reszta_n + 1] = z[1];
        if (++reszta_n < SBC_PROBKI)
            continue;
        reszta_n = 0;
        ramka(reszta);
    }
}

int glosnik_poll(struct pollfd *p)
{
    p[0] = (struct pollfd){ kanal, POLLIN, 0 };
    return 1;
}

void glosnik_obsluz(const struct pollfd *p)
{
    if (kanal < 0 || p[0].fd != kanal || p[0].revents == 0)
        return;
    for (int i = 0; i < 16; i++) {
        struct c1_komunikat k;
        int fd = -1;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(kanal, C1_UID_DZWIEK, C1_KIER_OD_DZWIEKU, &k, &fd);
        if (fd >= 0)
            close(fd);
        if (w == C1_ODB_PUSTO)
            return;
        if (w == C1_ODB_KONIEC) { /* the sound service ended: nadzorca brings the channel to the new one */
            otwarty = 0;
            zamknij();
            close(kanal);
            kanal = -1;
            return;
        }
        if (w != C1_ODB_JEST || k.typ != C1_KOM_DZWIEK_NAGRANO || !otwarty) /* its state is for others */
            continue;
        if (k.b == 1) { /* refused */
            c1_log(TAG, "usługa dźwięku nie dała dźwięku słuchawkom");
            otwarty = 0;
            zamknij();
        } else if (k.a > 0) {
            okres((uint32_t)k.a);
        }
    }
}

double glosnik_czas(double t)
{
    if (ostatni <= 0)
        return 0;
    if (t < ostatni + CISZA_S)
        return ostatni + CISZA_S;
    cisza();
    return 0;
}
