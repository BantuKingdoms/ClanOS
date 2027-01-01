/* C1 nadzorca — C1 beside another system (0.14.8 step 2, ADR 0076): the write window. Part of nadzorca (see main.c).
 *
 * The Instalator window asks for C1 in a free space of a disk with another system (INST_START a = C1_INST_OBOK, b = the
 * space's first MiB, c = the owner's D1 switch "Uruchamiaj C1 domyślnie"), in a partition made for C1 there (the same,
 * b = the partition's first MiB; ADR 0081), C1 anew in C1's own place there (the same, b =
 * the place's first MiB) or C1 away from it (a = C1_INST_USUN). The writing program never gets that disk: it gets a
 * device-mapper device "c1-okno" as large as the disk — "linear" (the same sectors of the disk) over the parts of the
 * write window (c1_okno_zapisu.h: the table's two places and the chosen space), "error" everywhere else. A sector of
 * someone else's partition is an I/O error from the kernel, whatever the writing program does.
 *
 * The window comes from the map of the disk (inst_mapa.c, checked field by field) by the same rule the writing program
 * uses (c1_okno_wybierz) — and before the device is made, from the kernel too: no partition the kernel knows of this disk
 * (sysfs) may lie in the window, but the segments of the job (C1's own in C1's place, or the one partition the user
 * chose for C1 to take whole — ADR 0081), exactly as the map has them. A map that lies cannot widen the window over
 * another system.
 * After the job: the device away, the kernel reads the new table, the boot entry (efi_wpis.c) — beside another system as
 * the switch says, C1 away: its entries away. */
#include "nadzorca.h"

#include <sys/sysmacros.h>

#include "c1_mapa.h"
#include "c1_okno_zapisu.h"
#include "c1_verity.h"

#define NAZWA_OKNA "c1-okno"

static struct {
    int jest;            /* the device exists (its job runs, or ended a moment ago) */
    int tryb, domyslnie; /* C1_INST_OBOK / C1_INST_USUN; the switch D1 */
    char dysk[32];
    uint8_t guid[16]; /* USUN: C1-EFI's GUID — its boot entries go once the table has gone */
    int guid_jest;
} okno_zap;

/* Whether the kernel's own partitions of disk `dysk` leave the window alone: none lies in it but exactly a partition
 * segment among a..b of the map (C1's own, or the partition C1 takes). 1 or 0. */
static int jadro_zgodne(const char *dysk, const struct c1_mapa_dysk *md, int a, int b, const struct c1_okno *o)
{
    char sciezka[160];
    struct dirent *de;
    uint64_t m = md->sektor / 512;
    size_t dl = strlen(dysk);
    int ok = 1, i, j;
    DIR *d;
    snprintf(sciezka, sizeof sciezka, SYS "/class/block/%s", dysk);
    if ((d = opendir(sciezka)) == NULL)
        return 0;
    while (ok && (de = readdir(d)) != NULL) {
        struct c1_czesc c;
        int c1 = 0;
        if (strncmp(de->d_name, dysk, dl) != 0)
            continue;
        if (c1_czesc_opis(SYS, de->d_name, &c) != 0) { /* fail closed (audit 0.16.0, N3): a partition the kernel
                                                        * knows but C1 cannot describe may lie anywhere */
            c1_log(TAG, "okno zapisu: partycja %s bez opisu w sysfs — odmowa", de->d_name);
            ok = 0;
            continue;
        }
        if (strcmp(c.dysk, dysk) != 0)
            continue;
        for (j = a; j <= b; j++)
            c1 |= md->c[j].rodzaj != C1_CZ_WOLNE && md->c[j].od * m == c.od_512 && md->c[j].dl * m == c.dl_512;
        for (i = 0; !c1 && i < o->n; i++)
            if (c.od_512 < (o->c[i].od + o->c[i].dl) * m && o->c[i].od * m < c.od_512 + c.dl_512) {
                c1_log(TAG, "okno zapisu: partycja %s (według jądra) leży w oknie — odmowa", de->d_name);
                ok = 0;
            }
    }
    closedir(d);
    return ok;
}

/* The device over disk `dysk` (dl_512 of 512-byte units): linear over the window's parts, error between. 0 or -1. */
static int utworz(const char *dysk, uint64_t dl_512, const struct c1_okno *o, char *wezel, size_t n)
{
    struct c1_dm_cel c[2 * C1_OKNO_CZESCI + 1];
    char sciezka[96];
    struct stat st;
    uint64_t poz = 0, m = o->sektor / 512;
    int i, k = 0;
    snprintf(sciezka, sizeof sciezka, DEV "/%s", dysk);
    if (stat(sciezka, &st) != 0 || !S_ISBLK(st.st_mode))
        return -1;
    for (i = 0; i < o->n; i++) {
        uint64_t od = o->c[i].od * m, dl = o->c[i].dl * m;
        if (od > poz)
            c[k++] = (struct c1_dm_cel){ poz, od - poz, "error", "" };
        c[k] = (struct c1_dm_cel){ od, dl, "linear", "" };
        snprintf(c[k].parametry, sizeof c[k].parametry, "%u:%u %llu", major(st.st_rdev), minor(st.st_rdev),
                 (unsigned long long)od);
        k++;
        poz = od + dl;
    }
    if (poz < dl_512)
        c[k++] = (struct c1_dm_cel){ poz, dl_512 - poz, "error", "" };
    c1_dm_usun(DEV, NAZWA_OKNA, 0); /* one left from a job nadzorca did not see end */
    return c1_dm_utworz(DEV, NAZWA_OKNA, c, k, 0, wezel, n);
}

/* The segments of the job and their window, checked against the kernel. 0 or C1_INST_BLAD_*. */
static int okno_zadania(const struct c1_dysk *t, const struct c1_mapa_dysk *md, int tryb, int mib, struct c1_okno *o)
{
    int a, b, zastap;
    if (md->sektor != (uint32_t)t->sektor || md->sektory != t->bajty / (uint64_t)t->sektor)
        return C1_INST_BLAD_ARG;
    if (c1_okno_wybierz(md, tryb == C1_INST_USUN, (uint64_t)mib, &a, &b, &zastap) != 0 || c1_okno_zbuduj(md, a, b, o) != 0)
        return C1_INST_BLAD_TABLICA;
    if (!jadro_zgodne(t->nazwa, md, a, b, o))
        return C1_INST_BLAD_TABLICA;
    if (tryb == C1_INST_OBOK && c1_mapa_mib(md->c[b].od + md->c[b].dl - md->c[a].od, md->sektor) < C1_OKNO_MIN_MIB)
        return C1_INST_BLAD_MALY;
    return 0;
}

int inst_okno(int okno, int nr, int tryb, int mib, int domyslnie)
{
    const struct c1_mapa_dysk *md;
    struct c1_dyski teraz;
    const struct c1_dysk *t;
    struct c1_okno o;
    char wezel[64];
    int fds[2], i, r;
    if (instalator()->pid > 0 || okno_zap.jest)
        return C1_INST_BLAD_TRWA;
    if ((i = inst_dysk_teraz(okno, nr, &teraz)) < 0)
        return i;
    t = &teraz.d[i];
    if (tryb == C1_INST_OBOK && !teraz.zrodlo[0])
        return C1_INST_BLAD_ZRODLO;
    if ((md = inst_mapa_dysku(nr, t->nazwa)) == NULL) /* the map of that very disk, or nothing */
        return C1_INST_BLAD_TABLICA;
    if ((r = okno_zadania(t, md, tryb, mib, &o)) != 0)
        return r;
    if (t->dane[0] && skarb_dane[0] && strcmp(t->dane, skarb_dane) == 0) /* skarbiec has its C1-DANE: closed first */
        return od_nowa_start(okno, nr, tryb, mib, domyslnie, t->nazwa);
    memset(&okno_zap, 0, sizeof okno_zap);
    okno_zap.guid_jest = tryb == C1_INST_USUN && t->efi[0] && efi_wpis_guid(t->efi, okno_zap.guid) == 0;
    if (utworz(t->nazwa, t->bajty / 512, &o, wezel, sizeof wezel) != 0) {
        c1_log(TAG, "okno zapisu: device-mapper nie utworzył urządzenia: %s", strerror(errno));
        return errno == EBUSY ? C1_INST_BLAD_ZAJETY : C1_INST_BLAD_ZAPIS;
    }
    okno_zap.jest = 1;
    fds[0] = tryb == C1_INST_OBOK ? otworz_urzadzenie(teraz.zrodlo, O_RDONLY) : zero;
    fds[1] = open(wezel, O_RDWR | O_EXCL | O_CLOEXEC | O_NOFOLLOW);
    if (fds[0] >= 0 && fds[1] >= 0)
        ladowacz_zwolnij_dysk(t->nazwa);
    r = fds[0] < 0 ? C1_INST_BLAD_ZRODLO : fds[1] < 0 ? C1_INST_BLAD_ZAPIS : inst_uruchom(fds, 2, tryb, okno, t->sektor, mib);
    if (fds[0] >= 0 && fds[0] != zero)
        close(fds[0]);
    if (fds[1] >= 0)
        close(fds[1]);
    if (r != 0) {
        inst_okno_koniec(0);
        return r;
    }
    okno_zap.tryb = tryb;
    okno_zap.domyslnie = domyslnie;
    snprintf(okno_zap.dysk, sizeof okno_zap.dysk, "%s", t->nazwa);
    c1_log(TAG, "instalator: %s — %s, okno zapisu: części %d (od %llu MiB), pid %d",
           tryb == C1_INST_USUN ? "usuwanie C1 z dysku" : "instalacja obok innego systemu", t->nazwa, o.n,
           (unsigned long long)(tryb == C1_INST_USUN ? 0 : (unsigned)mib), (int)instalator()->pid);
    return 0;
}

int inst_okno_koniec(int udane)
{
    int i, wpis = 0;
    if (!okno_zap.jest)
        return 0;
    for (i = 0; i < 50 && c1_dm_usun(DEV, NAZWA_OKNA, 0) != 0; i++) /* EBUSY while the last fd closes */
        usleep(20000);
    if (i == 50)
        c1_log(TAG, "okno zapisu: urządzenie zostaje (%s)", strerror(errno));
    okno_zap.jest = 0;
    if (udane && okno_zap.tryb == C1_INST_OBOK)
        wpis = efi_wpis_po_instalacji(okno_zap.dysk, okno_zap.domyslnie);
    else if (udane && okno_zap.tryb == C1_INST_USUN)
        efi_wpis_usun(okno_zap.dysk, okno_zap.guid_jest ? okno_zap.guid : NULL);
    return wpis;
}

/* The disk whose serial is "c1test" (the in-system test's NVMe, test-m1.sh): its name into `out`. 0 or -1. */
static int dysk_testu(char out[32])
{
    char p[96], b[32];
    struct dirent *de;
    DIR *d = opendir(SYS "/block");
    int jest = 0;
    while (d != NULL && !jest && (de = readdir(d)) != NULL) {
        snprintf(p, sizeof p, SYS "/block/%.40s/device/serial", de->d_name); /* NVMe: the controller's */
        if ((jest = de->d_name[0] != '.' && strlen(de->d_name) < 32 && c1_czytaj_plik(AT_FDCWD, p, b, sizeof b) > 0 &&
                    strncmp(b, "c1test", 6) == 0))
            snprintf(out, 32, "%s", de->d_name);
    }
    if (d != NULL)
        closedir(d);
    return jest ? 0 : -1;
}

int inst_okno_test(void)
{
    struct c1_okno o = { 512, 0, 2, { { 1, 2047 }, { 8192, 4096 }, { 0, 0 } } };
    char dysk[32], sciezka[96], wezel[64];
    int fd = -1, d;
    if (okno_zap.jest || instalator()->pid > 0 || dysk_testu(dysk) != 0)
        return -1;
    snprintf(sciezka, sizeof sciezka, DEV "/%s", dysk);
    if ((d = open(sciezka, O_RDONLY | O_CLOEXEC | O_NOFOLLOW)) < 0)
        return -1;
    {
        off_t rozm = lseek(d, 0, SEEK_END);
        close(d);
        if (rozm < 0)
            return -1;
        o.sektory = (uint64_t)rozm / 512;
    }
    if (o.sektory < 12288 || utworz(dysk, o.sektory, &o, wezel, sizeof wezel) != 0)
        return -1;
    fd = open(wezel, O_RDWR | O_CLOEXEC | O_NOFOLLOW);
    c1_dm_usun(DEV, NAZWA_OKNA, 1); /* away once the test closes it */
    c1_log(TAG, "test: okno zapisu nad %s (części 2)%s", dysk, fd < 0 ? " — nie otwarte" : "");
    return fd;
}
