/* C1 nadzorca — A/B after a start (ADR 0022). Part of nadzorca (see main.c).
 *
 * After an update GRUB starts the new slot once (grubenv: c1_proba = c1_start). When the system came up
 * (the desktop or the password screen for ROZRUCH_OK seconds, counted from the moment ekran said its picture is on the
 * screen — 0.10.9 step 2, S3: with i915 a version with a black screen must not be confirmed), nadzorca looks at the C1-EFI of every
 * internal disk: a try that started — and holds the very build that runs now (the build id of the slot
 * manifest = /rdzen/system/wydanie) — becomes the confirmed slot; a try GRUB went back from (c1_start is
 * not c1_proba) is cleared and reported in Ustawienia → Aktualizacje (INST_AB) and, once, in a window of gui (AB_NIEUDANA,
 * 0.10.5 step 1). Only the 1024 bytes of grubenv are
 * written. A stick (USB) is never touched. 0.13.0 step 2 (ADR 0057): at the same moment the TPM learns this C1's
 * generation (tpm.c); a C1 older than the TPM's generation confirms nothing. (0.8.2–0.9.1 then told skarbiec it may move a vault of format 1 to format 2 —
 * gone with format 1 in 0.10.0.) */
#include "nadzorca.h"
#include "c1_cmdline.h"

#define WYDANIE "/rdzen/system/wydanie"
#define ROZRUCH_OK 15.0

static uint8_t wydanie[16];
static int wydanie_jest, ab_zrobione, obraz; /* obraz: ekran said its first frame is on the screen (S3) */
static double ab_od;
static struct c1_komunikat ab_do_gui; /* AB_NIEUDANA waiting for gui (typ 0: none) */
char ab_nieudana[32]; /* the C1-EFI whose last try did not start (this session; for Ustawienia → Aktualizacje) */

void rozruch_wydanie(void)
{
    char t[40];
    if (c1_czytaj_plik(AT_FDCWD, WYDANIE, t, sizeof t) != 33 || t[32] != '\n' || c1_hex_bajty(t, wydanie, sizeof wydanie) != 0) {
        c1_log(TAG, "brak identyfikatora wydania — nowe miejsce A/B nie zostanie potwierdzone automatycznie");
        return;
    }
    wydanie_jest = 1;
}

/* 1: the build id of this C1 is known (/rdzen/system/wydanie, read once by rozruch_wydanie). */
int rozruch_wydanie_jest(void)
{
    return wydanie_jest;
}

/* 1: the slot's manifest names the very build that runs now (0.13.0: also ratunek.c, obraz_strefy.c). */
int rozruch_to_wydanie(const struct c1_manifest *m)
{
    return wydanie_jest && m->wersja != 0 && memcmp(m->wydanie, wydanie, sizeof wydanie) == 0;
}

/* A C1-EFI partition with grubenv (format 2): 0, *e and *fd open (`zapis`: for writing, exclusively), or -1. One place
 * for rozruch.c and ratunek.c (0.13.0 tidy-up). */
int c1efi_otworz(const char *efi, int zapis, struct c1_efi *e, int *fd)
{
    *fd = otworz_urzadzenie(efi, zapis ? O_RDWR | O_EXCL : O_RDONLY);
    if (*fd < 0 || zwiad_efi(efi, e) != 0 || !e->env_ok) { /* 0.31.0: read by zwiadowca */
        if (*fd >= 0)
            close(*fd);
        *fd = -1;
        return -1;
    }
    return 0;
}

/* Writes `env` as the grubenv of C1-EFI `p` (open for writing in fd): 0, or -1 with errno. */
int c1efi_zapisz_env(int fd, const struct c1_efi *p, const struct c1_grubenv *env)
{
    uint8_t g[C1_GRUBENV_BAJTY];
    c1_grubenv_zbuduj(env, g);
    return c1_pisz_calosc(fd, g, sizeof g, p->uklad.grubenv_off) == 0 && fdatasync(fd) == 0 ? 0 : -1;
}

/* 1: a try A/B waits on this disk and it is not this build (the next start may still go back). */
static int sprawdz_dysk(const char *efi)
{
    struct c1_efi p;
    struct c1_grubenv e;
    const struct c1_manifest *m;
    char w[16];
    enum c1_ab d;
    int fd, nr;
    if (c1efi_otworz(efi, 1, &p, &fd) != 0)
        return 0;
    e = p.env;
    nr = c1_slot_nr(e.start);
    m = nr >= 0 ? &p.slot[nr] : NULL;
    d = c1_ab_decyzja(&e, m != NULL && rozruch_to_wydanie(m));
    if (d == C1_AB_POTWIERDZ) { /* logged once it is on the disk (the tests read the disk right after the line) */
        e.slot = e.start;
        e.proba = 0;
        c1_wersja_tekst(m->wersja, w, sizeof w);
    } else if (d == C1_AB_NIEUDANA) {
        c1_log(TAG, "A/B: aktualizacja (miejsce %c) nie wystartowała — działa poprzednia wersja (%s, miejsce %c)", e.proba,
               efi, e.start ? e.start : '?');
        nr = c1_slot_nr(e.proba);
        ab_do_gui = c1_komunikat_nowy(C1_KOM_AB_NIEUDANA, 0, nr >= 0 ? (int32_t)p.slot[nr].wersja : 0,
                                      m != NULL ? (int32_t)m->wersja : 0, 0, 0, 0);
        e.proba = 0;
        snprintf(ab_nieudana, sizeof ab_nieudana, "%s", efi);
    }
    if (d != C1_AB_NIC) {
        akt_po_probie(); /* 0.25.6: the windows learn the disk without the trial */
        if (c1efi_zapisz_env(fd, &p, &e) != 0)
            c1_log(TAG, "A/B: zapis grubenv nieudany (%s): %s", efi, strerror(errno));
        else if (d == C1_AB_POTWIERDZ)
            c1_log(TAG, "A/B: nowa wersja %s wystartowała — potwierdzona (%s, miejsce %c)", w, efi, e.slot);
    }
    close(fd);
    return d == C1_AB_NIC && c1_slot_nr(e.proba) >= 0;
}

/* ekran's control channel (sender: ekran): EKRAN_OBRAZ — it may come again after a restart of ekran —, JEZYK and
 * SEN_EKRAN. */
void obsluz_ekran(void)
{
    for (int i = 0; i < 4 && sterowanie >= 0; i++) {
        struct c1_komunikat k;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(sterowanie, C1_UID_EKRAN, C1_KIER_DO_NADZORCY, &k, NULL);
        if (w == C1_ODB_PUSTO || w == C1_ODB_KONIEC) /* its end: the restart of ekran closes ours (uslugi.c) */
            return;
        if (w == C1_ODB_JEST && k.typ == C1_KOM_EKRAN_OBRAZ) {
            if (!obraz) {
                c1_log(TAG, "ekran pokazuje obraz — od teraz liczy się czas do potwierdzenia nowej wersji (A/B)");
                ratunek_obraz(); /* 0.13.0 step 3: the start reached the screen */
            }
            obraz = 1;
            sen_od_ekranu(C1_SEN_EKRAN_OBRAZ); /* a new ekran, started because the old one could not show it after sleep */
        } else if (w == C1_ODB_JEST && k.typ == C1_KOM_SEN_EKRAN) { /* 0.29.0 (ADR 0109) */
            sen_od_ekranu(k.a);
        } else if (w == C1_ODB_JEST && k.typ == C1_KOM_JEZYK) {
            jezyk_od_ekranu(&k); /* 0.28.0 (ADR 0100) */
        } else {
            c1_log(TAG, "odrzucono komunikat od ekranu");
        }
    }
}

/* 0.22.5: no picture BEZ_OBRAZU_S after the start (ekran never said EKRAN_OBRAZ) — the report goes once to an ordinary
 * FAT32 stick, if one is plugged in (never to a C1 stick: c1_pendrive_znajdz), so a black screen on new hardware can be
 * read: the log and the hardware, as in the rescue mode. */
#define BEZ_OBRAZU_S 90.0
static void raport_bez_obrazu(void)
{
    static int zrobiony;
    if (obraz || zrobiony || tryb_ratunkowy || od_startu_systemu() < BEZ_OBRAZU_S)
        return;
    zrobiony = 1;
    c1_log(TAG, "brak obrazu %.0f s po starcie — raport na pendrive (zwykły, z FAT32)", BEZ_OBRAZU_S);
    if (raport_zapisz(-1) != 0)
        c1_log(TAG, "brak obrazu: raportu nie zapisano (brak zwykłego pendrive'a z FAT32?)");
}

void rozruch_po_starcie(double t)
{
    struct c1_dyski l;
    enum etap_startu e = etap_startu();
    int i, czeka = 0;
    raport_bez_obrazu();
    if (ab_do_gui.typ != 0 && bateria_kanal >= 0) {
        if (c1_kanal_wyslij(bateria_kanal, &ab_do_gui, sizeof ab_do_gui, -1) == 0)
            c1_log(TAG, "A/B: okienko o nieudanej próbie — do pulpitu");
        ab_do_gui.typ = 0;
    }
    if (ab_zrobione || (e != E_PULPIT && e != E_HASLO) || !obraz || tryb_ratunkowy) /* the rescue mode: nothing */
        return;
    if (ab_od == 0) {
        ab_od = t;
        return;
    }
    if (t - ab_od < ROZRUCH_OK || instalator()->pid > 0)
        return;
    ab_zrobione = 1;
    if (tpm_blokada()) { /* 0.13.0 step 2: an older C1 than the TPM knows is never confirmed */
        c1_log(TAG, "A/B: ta wersja jest starsza niż generacja w TPM — bez potwierdzenia");
        return;
    }
    tpm_potwierdzony(); /* the TPM learns this generation (tpm.c) */
    efi_wpis_przy_starcie(); /* 0.14.8 step 1: "Clan C1" in the firmware's boot entries, made again if lost */
    if (c1_dyski_skanuj(SYS, &l) == 0)
        for (i = 0; i < l.n; i++)
            if (l.d[i].efi[0] && l.d[i].dane[0])
                czeka |= sprawdz_dysk(l.d[i].efi);
    if (czeka)
        c1_log(TAG, "A/B: próba innej wersji czeka");
}
