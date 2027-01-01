/* C1 nadzorca — the welcome screen (0.28.0, #114, ADR 0101): what C1 started from, told to gui before its first frame;
 * the Instalator in the welcome screen's place. Part of nadzorca (see main.c).
 *
 * gui shows it when C1 started from a C1 stick or from its disc (the ISO, a virtual machine) and the vault has no desktop
 * arrangement yet — a stick used before starts as always, and so does any start of a stick with the vault of the
 * computer's disk. A computer with C1 on its disk (0.28.5, ADR 0106): on the stick's first start — its C1-DANE was never
 * used — skarbiec gets the stick's partition and not the disk's, so the welcome screen comes at once, without the password
 * of the disk's vault; it says that there is a C1 here, and "Użyj C1 z tego komputera" closes the session and opens it
 * again on the disk's vault, as every later start of the stick does.
 * Never on the test copy (its tests click the desktop at once), unless the test asks with the disk-mark
 * "c1-test-powitanie" (as a stick) or "c1-test-plyta" (what it really started from). */
#include "nadzorca.h"

#define ZNAK_TESTU "c1-test-powitanie"
#define ZNAK_PLYTY "c1-test-plyta"

/* C1_POWIT_*: a stick; else a medium with this very C1; else the disc — C1 has no driver of CD drives (jadro/c1.config), so
 * the ISO (a virtual machine) is what is left: the system runs, and neither its C1-EFI nor the disk the firmware started
 * from is anywhere. */
static int nosnik_startu(void)
{
    struct c1_efi e;
    const char *nazwa;
    char dysk[32];
    if (start_z_pendrive())
        return C1_POWIT_PENDRIVE;
    return ratunek_nosnik(0, &e, &nazwa) < 0 && efi_dysk_startu(dysk) < 0 ? C1_POWIT_PLYTA : C1_POWIT_NIE;
}

static int c1_na_dysku; /* this start is the stick's first one and the disk's vault is closed */

static int wolno(void)
{
    return !kopia_testowa() || dysk_ze_znakiem(ZNAK_TESTU) || dysk_ze_znakiem(ZNAK_PLYTY);
}

/* skarbiec's first start, one C1-DANE on the computer's disk and one on a stick, `usb` (urzadzenia.c). */
int powitanie_na_c1(const char *usb)
{
    if (!start_z_pendrive() || !dane_puste(usb) || !wolno())
        return 0;
    c1_na_dysku = 1;
    c1_log(TAG, "powitanie: pierwszy start tego pendrive'a, a C1 jest też na dysku — magazyn na dysku zostaje zamknięty");
    return 1;
}

/* POWITANIE_DYSK from gui (prosby_pulpitu.c). */
void powitanie_dysk(void)
{
    if (!c1_na_dysku) {
        c1_log(TAG, "powitanie: odrzucono prośbę o C1 z dysku");
        return;
    }
    c1_log(TAG, "powitanie: C1 z tego komputera — sesja zamyka się i otwiera z magazynem na dysku");
    c1_na_dysku = 0;
    dane_z_dysku();
    zamknij_sesje();
}

/* gui's fd 5 has just been made (zasoby.c) and nothing went to it yet: gui waits for this message before it draws. */
void powitanie_nowy_gui(void)
{
    static int nosnik = -1; /* once: the medium of the start does not change */
    struct c1_komunikat k;
    komputer_prosba(0); /* the last gui asked, not this one */
    if (bateria_kanal < 0)
        return;
    if (nosnik < 0) {
        nosnik = nosnik_startu();
        c1_log(TAG, "C1 wystartował z: %s", nosnik == C1_POWIT_PENDRIVE ? "pendrive'a" : nosnik == C1_POWIT_PLYTA ? "płyty"
                                                                                                                   : "dysku");
        if (kopia_testowa() && !dysk_ze_znakiem(ZNAK_PLYTY))
            nosnik = wolno() ? C1_POWIT_PENDRIVE : C1_POWIT_NIE;
    }
    if (start_z_pendrive() && dane_na_dysku()) /* the computer's own C1, also when its desktop was never changed */
        nosnik = C1_POWIT_NIE;
    k = c1_komunikat_nowy(C1_KOM_POWITANIE, 0, nosnik, nosnik != C1_POWIT_NIE && stan_skarbca == C1_SKARB_TRWALY,
                          nosnik == C1_POWIT_PENDRIVE && c1_na_dysku, 0, 0);
    if (c1_kanal_wyslij(bateria_kanal, &k, sizeof k, -1) != 0)
        c1_log(TAG, "powitanie: gui nie przyjęło wiadomości");
}

/* gui asks for the Instalator (prosby_pulpitu.c): in the welcome screen its window knows it from its argument. */
void powitanie_instalator(int w_powitaniu)
{
    struct usluga *u = usluga_profilu(c1_apl_profil(C1_APL_INSTALACJA));
    if (u != NULL && u->pid <= 0)
        snprintf(u->argument, sizeof u->argument, "%s", w_powitaniu ? "powitanie" : "");
}
