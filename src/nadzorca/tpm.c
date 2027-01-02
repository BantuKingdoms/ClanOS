/* C1 nadzorca — the TPM (0.13.0 step 2, ADR 0057). Part of nadzorca (see main.c).
 *
 * Only nadzorca talks to the TPM: /dev/tpm0 is opened for one command at a time and closed at once, nobody else gets
 * the node (one owner of a resource, niezmiennik 7; t_sprzet). The frames and the record: c1_tpm.h (pure, test_tpm,
 * fuzz_tpm). What C1 keeps there (one NV index of 64 B, C1_TPM_INDEKS, written with an empty password, no lockout):
 *  - the generation of C1 (C1_GENERACJA): raised by a confirmed start of a newer generation (rozruch.c, 15 s after
 *    the desktop); a C1 whose generation is lower — an older version with a hole fixed since — does not open the data:
 *    skarbiec starts without C1-DANE (uslugi.c), gui and Ustawienia → Aktualizacje say why (OCHRONA, flag STARSZA; the
 *    owner's decision 2026-11-26). The way out: a newer C1 (an update, or the Instalator from a stick).
 *  - for up to three vaults the generation of the header after the first write of a session (SKARB_EPOKA from
 *    skarbiec, only a generation already on the disk): a vault opened older than that was rolled back to an earlier copy
 *    — marked in the TPM until the owner's "To moje dane" in gui's window (flag COFNIETE); the data stays usable.
 * TPM 1.2 (ThinkPad X230), no TPM, or a TPM 2.0 C1 cannot use (its owner's password set by another system, no room):
 * C1 works as before 0.13, and says so. Write once per start at most (an NV index wears out). Nothing of the record
 * reaches the log but the generations. */
#include "nadzorca.h"

#include "c1_bytes.h"
#include "c1_tpm.h"

#define TPM_WEZEL DEV "/tpm0"
#define TPM_WERSJA SYS "/class/tpm/tpm0/tpm_version_major"

static int rodzaj = C1_TPM_BRAK, flagi, gui_wyslano, ust_wyslano, dane_jest;
static struct c1_tpm_rekord rekord;
static uint8_t dane_id[8];
static uint64_t dane_gen;

/* 0.22.4: how long one command may take (an NV write of a firmware TPM: well under a second) */
#define TPM_LIMIT_MS 5000
static int milczy; /* the TPM did not answer in TPM_LIMIT_MS: not asked again until the next start */

/* One command and its reply; a warning (retry, yielded, testing) is tried again a little later. 0 and *o, or -1.
 * 0.22.4: non-blocking (the kernel sends the command from its work queue, poll says when the reply is there) — a TPM
 * that hangs must not hold the start: nadzorca asks it before ekran draws anything, the rescue mode too. On a silent
 * TPM the node stays open: closing it would wait for the command (tpm-dev-common.c, flush_work in release). */
static int rozmowa(enum c1_tpm_polecenie p, const uint8_t *dane, struct c1_tpm_odpowiedz *o)
{
    uint8_t b[C1_TPM_RAMKA], r[4096];
    size_t n = c1_tpm_polecenie(p, dane, b, sizeof b);
    int raz, wynik = -1;
    memset(o, 0, sizeof *o);
    for (raz = 0; raz < 5 && !milczy; raz++) {
        int fd = open(TPM_WEZEL, O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
        struct pollfd pfd;
        ssize_t w;
        uint32_t rc;
        if (fd < 0)
            return -1;
        do
            w = write(fd, b, n);
        while (w < 0 && errno == EINTR);
        pfd.fd = fd, pfd.events = POLLIN, pfd.revents = 0;
        if (w == (ssize_t)n) {
            int c;
            do
                c = poll(&pfd, 1, TPM_LIMIT_MS);
            while (c < 0 && errno == EINTR);
            if (c == 0) {
                milczy = 1; /* fd left open on purpose (see above) */
                c1_log(TAG, "TPM: brak odpowiedzi w %d s — start bez TPM", TPM_LIMIT_MS / 1000);
                return -1;
            }
            do
                w = c > 0 ? read(fd, r, sizeof r) : -1;
            while (w < 0 && errno == EINTR);
        } else {
            w = -1;
        }
        close(fd);
        if (w < 0 || c1_tpm_odpowiedz(p, r, (size_t)w, o) != 0) {
            memset(o, 0, sizeof *o);
            return -1;
        }
        rc = c1_tpm_rc(o->rc);
        wynik = 0;
        if (rc != C1_TPM_RC_RETRY && rc != C1_TPM_RC_YIELDED && rc != C1_TPM_RC_TESTING)
            break;
        struct timespec t = { 0, 100 * 1000 * 1000 };
        nanosleep(&t, NULL);
    }
    return milczy ? -1 : wynik;
}

static int zapisz(const char *po_co)
{
    struct c1_tpm_odpowiedz o;
    uint8_t b[C1_TPM_REKORD];
    c1_tpm_rekord_zbuduj(&rekord, b);
    if (rozmowa(C1_TPM_PISZ, b, &o) != 0 || o.rc != 0) {
        c1_log(TAG, "TPM: zapis nieudany (%s, kod 0x%x) — dalej bez TPM", po_co, (unsigned)o.rc);
        rodzaj = C1_TPM_ZAJETY;
        return -1;
    }
    return 0;
}

static void zajety(const char *dlaczego, uint32_t rc)
{
    c1_log(TAG, "TPM 2.0: C1 nie może z niego korzystać (%s, kod 0x%x) — bez licznika wersji i sprawdzania danych",
           dlaczego, (unsigned)rc);
    rodzaj = C1_TPM_ZAJETY;
}

/* Our index: there and as C1 defines it (read it), or none yet (define it, write an empty record). */
static void otworz_rekord(void)
{
    struct c1_tpm_odpowiedz o;
    if (rozmowa(C1_TPM_PUBLICZNY, NULL, &o) != 0) {
        zajety("brak odpowiedzi", 0);
        return;
    }
    if (c1_tpm_rc(o.rc) == C1_TPM_RC_HANDLE) {
        if (rozmowa(C1_TPM_ZALOZ, NULL, &o) != 0 || o.rc != 0) {
            zajety(c1_tpm_rc(o.rc) == C1_TPM_RC_BAD_AUTH ? "hasło właściciela ustawione przez inny system"
                                                           : "nie można założyć miejsca C1",
                   o.rc);
            return;
        }
        memset(&rekord, 0, sizeof rekord);
        rodzaj = C1_TPM_20;
        if (zapisz("nowe miejsce C1") == 0)
            c1_log(TAG, "TPM 2.0: założono miejsce C1 (licznik wersji, sprawdzanie danych)");
        return;
    }
    if (!c1_tpm_indeks_nasz(&o)) {
        zajety("miejsce C1 ma inne ustawienia niż C1 zakłada", o.rc);
        return;
    }
    if (rozmowa(C1_TPM_CZYTAJ, NULL, &o) != 0) {
        zajety("odczyt nieudany", 0);
        return;
    }
    if (c1_tpm_rc(o.rc) == C1_TPM_RC_NV_UNINITIALIZED) { /* defined, the power went before the first write */
        memset(&rekord, 0, sizeof rekord);
        rodzaj = C1_TPM_20;
        zapisz("pierwszy zapis");
        return;
    }
    if (o.rc != 0 || c1_tpm_rekord_czytaj(o.dane, &rekord) != 0) {
        zajety("zapis C1 nieczytelny", o.rc);
        return;
    }
    rodzaj = C1_TPM_20;
}

/* At the start of nadzorca, before skarbiec: what TPM there is, and is this C1 older than the generation in it. */
void tpm_start(void)
{
    char t[8];
    ssize_t n = c1_czytaj_plik(AT_FDCWD, TPM_WERSJA, t, sizeof t);
    if (n == 2 && t[0] == '1' && t[1] == '\n') {
        rodzaj = C1_TPM_12;
        c1_log(TAG, "TPM 1.2: C1 korzysta tylko z TPM 2.0 — bez licznika wersji i sprawdzania danych");
        return;
    }
    if (n != 2 || t[0] != '2' || t[1] != '\n') {
        c1_log(TAG, "TPM: brak — bez licznika wersji i sprawdzania danych");
        return;
    }
    otworz_rekord();
    if (rodzaj != C1_TPM_20)
        return;
    c1_log(TAG, "TPM 2.0: generacja w TPM %u, tej wersji C1 %d", (unsigned)rekord.generacja, C1_GENERACJA);
    if (rekord.generacja > C1_GENERACJA) {
        flagi |= C1_OCHR_FL_STARSZA;
        c1_log(TAG, "TPM: ta wersja C1 jest starsza niż ta, którą miał ten komputer — dane zostają zamknięte");
    }
}

int tpm_blokada(void)
{
    return (flagi & C1_OCHR_FL_STARSZA) != 0;
}

/* The start is confirmed (rozruch.c): the TPM learns this generation, when it is newer. */
void tpm_potwierdzony(void)
{
    if (rodzaj != C1_TPM_20 || rekord.generacja >= C1_GENERACJA)
        return;
    rekord.generacja = C1_GENERACJA;
    if (zapisz("generacja") == 0)
        c1_log(TAG, "TPM: zapisano generację %d — starsze wersje C1 nie otworzą danych", C1_GENERACJA);
}

/* SKARB_EPOKA (skarbiec, checked by c1_kom_skarb.c). */
void tpm_epoka(const struct c1_komunikat *k)
{
    uint8_t id[8];
    uint64_t gen = c1_kom_u64(k->c, k->d);
    c1_write32(id, (uint32_t)k->a);
    c1_write32(id + 4, (uint32_t)k->b);
    if (!dane_jest || memcmp(id, dane_id, sizeof id) != 0 || gen > dane_gen)
        dane_gen = gen;
    memcpy(dane_id, id, sizeof id);
    dane_jest = 1;
    if (rodzaj != C1_TPM_20)
        return;
    if (k->e == 0) {
        enum c1_tpm_ocena o = c1_tpm_ocen(&rekord, id, gen);
        int bylo = flagi & C1_OCHR_FL_COFNIETE;
        flagi = o == C1_TPM_COFNIETE_DANE ? flagi | C1_OCHR_FL_COFNIETE : flagi & ~C1_OCHR_FL_COFNIETE;
        if (o == C1_TPM_COFNIETE_DANE && !bylo)
            c1_log(TAG, "TPM: dane na dysku są starsze niż przy ostatnim zapisie — czekam na decyzję właściciela");
        if (o == C1_TPM_COFNIETE_DANE && c1_tpm_oznacz_cofniete(&rekord, id))
            zapisz("dane cofnięte");
    } else if (!(flagi & C1_OCHR_FL_COFNIETE) && c1_tpm_zapamietaj(&rekord, id, gen, 0)) {
        if (zapisz("stan danych") == 0)
            c1_log(TAG, "TPM: zapamiętano stan danych (pierwszy zapis po otwarciu)");
    }
    gui_wyslano = ust_wyslano = 0; /* the flags may have changed */
}

/* OCHRONA MOJE_DANE from gui: the owner says the older data is theirs (a copy they restored). */
void tpm_moje_dane(void)
{
    if (rodzaj != C1_TPM_20 || !(flagi & C1_OCHR_FL_COFNIETE) || !dane_jest)
        return;
    c1_tpm_zapamietaj(&rekord, dane_id, dane_gen, 1);
    if (zapisz("decyzja właściciela") != 0)
        return;
    flagi &= ~C1_OCHR_FL_COFNIETE;
    c1_log(TAG, "TPM: właściciel potwierdził starsze dane („To moje dane”)");
    gui_wyslano = ust_wyslano = 0;
}

/* OCHRONA TEST (the test image's program only): the generation in the TPM as a newer C1 would leave it. */
void tpm_test(int generacja)
{
    if (rodzaj != C1_TPM_20) {
        odpowiedz_testowi(-1, -1);
        return;
    }
    rekord.generacja = (uint32_t)generacja;
    c1_log(TAG, "TPM: generacja %d na prośbę programu testowego", generacja);
    odpowiedz_testowi(zapisz("test") == 0 ? 0 : -1, -1);
}

int tpm_2(void)
{
    return rodzaj == C1_TPM_20;
}

/* One line for the rescue mode's report (ratunek.c). */
const char *tpm_opis(void)
{
    static char t[96];
    if (rodzaj == C1_TPM_20)
        snprintf(t, sizeof t, "TPM 2.0: generacja w TPM %u, tej wersji %d%s", (unsigned)rekord.generacja, C1_GENERACJA,
                 flagi & C1_OCHR_FL_COFNIETE ? ", dane cofnięte" : "");
    else
        snprintf(t, sizeof t, "TPM: %s", rodzaj == C1_TPM_12 ? "1.2 (nieużywany)" : rodzaj == C1_TPM_ZAJETY ? "niedostępny" : "brak");
    return t;
}

void tpm_nowy_gui(void)
{
    gui_wyslano = 0;
}

void tpm_nowe_ustawienia(void)
{
    ust_wyslano = 0;
}

/* The state to gui (not the password screen) and Ustawienia → Aktualizacje, once per channel and after a change. */
void tpm_okresowe(void)
{
    struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_OCHRONA, 0, C1_OCHR_STAN, rodzaj, flagi,
                                              rodzaj == C1_TPM_20 ? (int32_t)rekord.generacja : 0, 0);
    if (!gui_wyslano && bateria_kanal >= 0)
        gui_wyslano = c1_kanal_wyslij(bateria_kanal, &k, sizeof k, -1) == 0;
    if (!ust_wyslano && akt_kanal >= 0)
        ust_wyslano = c1_kanal_wyslij(akt_kanal, &k, sizeof k, -1) == 0;
}
