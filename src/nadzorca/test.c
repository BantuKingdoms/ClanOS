/* C1 nadzorca — the test channel (test image only). Part of nadzorca (see main.c). */
#include "nadzorca.h"

int test_kanal = -1;  /* our end of the test channel (test image) */
pid_t test_pid;

void odpowiedz_testowi(int wynik, int fd)
{
    struct c1_komunikat k = c1_komunikat_nowy(fd >= 0 ? C1_KOM_TEST_GNIAZDO : C1_KOM_TEST_WYNIK, 0,
                                              fd >= 0 ? 0 : wynik, 0, 0, 0, 0);
    if (c1_kanal_wyslij(test_kanal, &k, sizeof k, fd) != 0)
        c1_log(TAG, "odpowiedź dla testu: %s", strerror(errno));
}

/* 0.29.5 (ADR 0112): the test program as a child of nadzorca and nothing more — root, in nadzorca's sandbox alone. */
static int proba_nadzorcy(void)
{
    pid_t pid = fork();
    if (pid == 0) {
        char *const argv[] = { (char *)TEST, (char *)"--proba-nadzorcy", NULL };
        char *const envp[] = { NULL };
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        execve(TEST, argv, envp);
        _exit(127);
    }
    if (pid < 0)
        return -1;
    proba.nazwa = "proba-nadzorcy"; /* its log goes to the console as nadzorca's own: no pipe */
    proba.pid = pid;
    c1_log(TAG, "uruchomiono próbę klatki nadzorcy (pid %d)", (int)pid);
    return 0;
}

/* The test program in the place of a client: 1 and the channel for it (*fd, -1: none), 0: the message asks for something else. */
static int kanal_dla_testu(const struct c1_komunikat *k, int *fd)
{
    switch (k->typ) {
    case C1_KOM_TEST_FILMY: /* 0.10.9 steps 2 and 5: a zone's VMM (b=1: the test decoder / engine — no card) */
        *fd = filmy_dla_strefy(k->a, k->b);
        return 1;
    case C1_KOM_TEST_POSREDNIK:
        *fd = posrednik_dla_strefy(k->a, k->b);
        return 1;
    case C1_KOM_TEST_OKNO: /* 0.14.8 step 2: the kernel refuses a write outside the write window */
        *fd = inst_okno_test();
        return 1;
    case C1_KOM_TEST_DZWIEK: /* 0.12.0 step 1: a client of the sound service */
        *fd = dzwiek_dla_testu(k->a, k->b);
        return 1;
    case C1_KOM_TEST_BLUETOOTH: /* 0.31.5: …and of Bluetooth */
        *fd = bt_dla_testu(k->a);
        return 1;
    default:
        return 0;
    }
}

void obsluz_test(void)
{
    struct c1_komunikat k;
    enum c1_odbior_wynik w = c1_odbierz_komunikat(test_kanal, 0, C1_KIER_DO_NADZORCY, &k, NULL);
    int fd = -1;

    if (w == C1_ODB_PUSTO)
        return;
    if (w == C1_ODB_KONIEC) {
        close(test_kanal);
        test_kanal = -1;
        return;
    }
    if (w != C1_ODB_JEST) {
        odpowiedz_testowi(-1, -1);
        return;
    }
    if (k.typ == C1_KOM_TEST_POLACZ || k.typ == C1_KOM_TEST_SKARB) {
        fd = k.typ == C1_KOM_TEST_POLACZ ? kanal_do_ekranu(k.a, k.b, k.c) : kanal_do_skarbca(k.a, 0);
        if (fd < 0) {
            odpowiedz_testowi(-1, -1);
        } else {
            odpowiedz_testowi(0, fd);
            close(fd);
        }
    } else if (kanal_dla_testu(&k, &fd)) {
        odpowiedz_testowi(-1, fd);
        if (fd >= 0)
            close(fd);
    } else if (k.typ == C1_KOM_OCHRONA && k.a == C1_OCHR_TEST) { /* 0.13.0 step 2: a newer C1's generation */
        tpm_test(k.b);
    } else if (k.typ == C1_KOM_URUCHOM) {
        uruchom_aplikacje(k.a);
        odpowiedz_testowi(0, -1);
    } else if (k.typ == C1_KOM_URUCHOM_STREFE && k.c != 0) { /* 0.14.0 step 1b: an image of the Sklep — the answer when done */
        if (sklep_prosba(k.a, k.c, 1, k.d) != 0)
            odpowiedz_testowi(-2, -1); /* 0.14.0 step 2a: -2 = not started (the catalog not ready yet, busy) */
    } else if (k.typ == C1_KOM_URUCHOM_STREFE) { /* 0.10.0: also a hostile guest (b: its test mode) */
        strefa_uruchom(k.a, k.b, 1);
        odpowiedz_testowi(0, -1);
    } else if (k.typ == C1_KOM_STREFA_BALON) { /* 0.10.1 step 2: the balloon's mechanics (test-strefa) */
        strefa_balon((int)k.obiekt, k.a);
        odpowiedz_testowi(0, -1);
    } else if (k.typ == C1_KOM_POBRANIE_DECYZJA) { /* 0.11.0 step 2: a hostile zone's file, decided by the test */
        pobranie_decyzja(&k);
        odpowiedz_testowi(0, -1);
    } else if (k.typ == C1_KOM_STREFA_WYCZYSC) { /* 0.10.0 step 5: "Wyczyść dane sesji" of the test zone */
        sesje_prosba(&k, 1);
        odpowiedz_testowi(0, -1);
    } else if (k.typ == C1_KOM_TEST_PROBA && k.a == 0 && proba.pid == 0) {
        if (proba_nadzorcy() != 0)
            odpowiedz_testowi(-1, -1);
    } else if (k.typ == C1_KOM_TEST_PROBA && proba.pid == 0) {
        static struct c1_profil p;
        static char nazwa[32];
        p = profile[k.a];
        snprintf(nazwa, sizeof nazwa, "proba-%s", profile[k.a].nazwa);
        p.nazwa = nazwa;
        proba.nazwa = nazwa;
        if (uruchom(&proba, &p, NULL, 0) <= 0)
            odpowiedz_testowi(-1, -1);
        else
            c1_log(TAG, "uruchomiono próbę klatki „%s” (pid %d)", profile[k.a].nazwa, (int)proba.pid);
    } else {
        odpowiedz_testowi(-1, -1);
    }
}

static int test_start = -1; /* a byte here: the waiting process becomes the test program */

/* The test program plays the attacker and the world outside (disks, networks, other computers): it must not live in
 * nadzorca's sandbox, which every child inherits — so its process is made before that closes, and waits. */
void test_przygotuj(void)
{
    int para[2], start[2];
    struct stat st;
    if (stat(TEST, &st) != 0)
        return;
    if (c1_kanal_utworz(para) != 0 || pipe2(start, O_CLOEXEC) != 0)
        c1_koniec(TAG, "program testowy: %s", strerror(errno));
    test_pid = fork();
    if (test_pid < 0)
        c1_koniec(TAG, "fork: %s", strerror(errno));
    if (test_pid == 0) {
        char *const argv[] = { (char *)TEST, NULL };
        char *const envp[] = { NULL };
        char znak;
        sigset_t none;
        close(start[1]);
        if (read(start[0], &znak, 1) != 1) /* nadzorca ended before */
            _exit(126);
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        if (dup2(para[1], 3) < 0)
            _exit(126);
        execve(TEST, argv, envp);
        _exit(127);
    }
    close(para[1]);
    close(start[0]);
    test_kanal = para[0];
    test_start = start[1];
}

void test_uruchom(void)
{
    if (test_start < 0)
        return;
    if (write(test_start, "", 1) != 1)
        c1_koniec(TAG, "program testowy: %s", strerror(errno));
    close(test_start);
    test_start = -1;
    c1_log(TAG, "uruchomiono program testowy (pid %d)", (int)test_pid);
}
