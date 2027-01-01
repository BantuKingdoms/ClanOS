/* C1 — in-system test: the scenario of scripts/test-powrot.sh (0.22.0 step 8, ADR 0090 Z1). The script adds a disk with
 * the serial number "c1-test-powrot" alongside "c1-test-aktualizacji", "c1-test-sklep" and "c1-test-opis": nadzorca uses
 * the test server for updates and the Sklep, while this program runs the test zone once in TRYB_DYSK (so its disk in
 * skarbiec counts starts across the return update: 1 on Beta, 2 after updating to Main's code) and then enters
 * t_opis_scenariusz so the script drives Notatki, Ustawienia and Sklep by names. */
#include "c1_test.h"

int t_powrot_scenariusz(void)
{
    int i;
    for (i = 0; i < 600 && find_process("gui") <= 0; i++)
        msleep(100);
    msleep(3000); /* nadzorca has read the saved sessions (C1_OB_STREFY) before TRYB_DYSK asks for its disk */
    c1_log(TAG, "powrot: tryb testu powrotu — dysk sesji");
    strefa_raz(C1_STREFA_TRYB_DYSK, 300);
    c1_log(TAG, "powrot: dysk sesji gotowy");
    return t_opis_scenariusz();
}
