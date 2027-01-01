/* C1 — host test: why a zone ended (src/nadzorca/strefy_powod.c; 0.10.1 step 1, S3). The VMM's exit status and its
 * sandbox's memory events → the reason gui shows; before 0.10.1 every SIGKILL was "the computer ran out of memory". */
#include <signal.h>

#include "c1_komunikat.h"
#include "c1_posrednik.h"
#include "c1_test_host.h"
#include "strefy_powod.h"

#define WYJSCIE(k) ((k) << 8)  /* a status of exit(k) (wait(2)) */
#define SYGNAL(s) (s)          /* a status of a signal s */

int main(void)
{
    struct strefa_zdarzenia nic = { 0, 0 }, limit = { 1, 1 }, komputer = { 0, 1 }, nie_wiem = { -1, -1 };
    /* the VMM's own exit codes */
    EXPECT(strefa_powod_konca(WYJSCIE(0), &nic) == 0);
    EXPECT(strefa_powod_konca(WYJSCIE(C1_STREFA_KONIEC_AWARIA), &nic) == C1_STREFA_KONIEC_AWARIA);
    EXPECT(strefa_powod_konca(WYJSCIE(C1_STREFA_KONIEC_PAMIEC), &nic) == C1_STREFA_KONIEC_PAMIEC);
    EXPECT(strefa_powod_konca(WYJSCIE(1), &nic) == C1_STREFA_KONIEC_BLAD);   /* c1_koniec() */
    /* 0.14.0 step 1b: an application from the Sklep — not installed, its image wrong (nadzorca deletes it) */
    EXPECT(strefa_powod_konca(WYJSCIE(C1_STREFA_BRAK_OBRAZU), &nic) == C1_STREFA_BRAK_OBRAZU);
    EXPECT(strefa_powod_konca(WYJSCIE(C1_STREFA_KONIEC_OBRAZ), &nic) == C1_STREFA_KONIEC_OBRAZ);
    EXPECT(strefa_powod_konca(WYJSCIE(C1_STREFA_ZA_MALO_PAMIECI), &nic) == C1_STREFA_KONIEC_BLAD);
    EXPECT(strefa_powod_konca(WYJSCIE(C1_STREFA_KONIEC_LIMIT), &nic) == C1_STREFA_KONIEC_BLAD); /* not the VMM's to say */
    EXPECT(strefa_powod_konca(WYJSCIE(159), &nic) == C1_STREFA_KONIEC_BLAD); /* seccomp */
    /* SIGKILL: the sandbox's own limit, the computer's memory, or neither */
    EXPECT(strefa_powod_konca(SYGNAL(SIGKILL), &limit) == C1_STREFA_KONIEC_LIMIT);
    EXPECT(strefa_powod_konca(SYGNAL(SIGKILL), &komputer) == C1_STREFA_KONIEC_PAMIEC_C1);
    EXPECT(strefa_powod_konca(SYGNAL(SIGKILL), &nic) == C1_STREFA_KONIEC_BLAD);
    EXPECT(strefa_powod_konca(SYGNAL(SIGKILL), &nie_wiem) == C1_STREFA_KONIEC_PAMIEC_C1); /* as before 0.10.1 */
    EXPECT(strefa_powod_konca(SYGNAL(SIGKILL), NULL) == C1_STREFA_KONIEC_PAMIEC_C1);
    /* any other signal: an error */
    EXPECT(strefa_powod_konca(SYGNAL(SIGSEGV), &limit) == C1_STREFA_KONIEC_BLAD);
    EXPECT(strefa_powod_konca(SYGNAL(SIGSYS), &nic) == C1_STREFA_KONIEC_BLAD);
    /* 0.28.0: "rysuje procesorem" — silent where the card has no fast graphics at all, said where it should have worked */
    EXPECT(!strefa_procesor_okienko(C1_POSR_KARTA_NIE, C1_STREFA_PROC_BEZ_MOSTU));
    EXPECT(!strefa_procesor_okienko(C1_POSR_KARTA_BRAK, C1_STREFA_PROC_BEZ_MOSTU));
    EXPECT(strefa_procesor_okienko(C1_POSR_KARTA_UMIE, C1_STREFA_PROC_BEZ_MOSTU));
    EXPECT(strefa_procesor_okienko(C1_POSR_KARTA_BLAD, C1_STREFA_PROC_BEZ_MOSTU));
    EXPECT(strefa_procesor_okienko(C1_POSR_KARTA_UMIE, C1_STREFA_PROC_POSREDNIK));
    EXPECT(strefa_procesor_okienko(C1_POSR_KARTA_UMIE, C1_STREFA_PROC_MIMO_KARTY));
    return C1_TEST_KONIEC("test_powod_strefy");
}
