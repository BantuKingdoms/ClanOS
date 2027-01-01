/* C1 — what the report onto a USB stick did, in words (c1_raport_opis.h). */
#include "c1_raport_opis.h"

#include <stdio.h>

#include "c1_jezyk.h"
#include "c1_komunikat.h"

const char *c1_raport_opis(int stan, int e, char *b, size_t n)
{
    switch (stan) {
    case C1_RAP_ZAPISUJE:
        return T("Zapisuję raport na pendrive…");
    case C1_RAP_ZAPISANY:
        if (e == 0)
            snprintf(b, n, T("Raport zapisany na pendrivie: C1RAPORT.TXT. Możesz go wyjąć."));
        else
            snprintf(b, n, T("Raport zapisany na pendrivie: C1RAPOR%d.TXT. Możesz go wyjąć."), e);
        return b;
    case C1_RAP_BRAK_PENDRIVE:
        return T("Nie widzę pendrive'a. Włóż pendrive (FAT32) i spróbuj jeszcze raz.");
    case C1_RAP_BLAD:
        return e == C1_INST_BLAD_FAT ? T("Pendrive nie ma systemu plików FAT32. Użyj innego.")
               : e == C1_INST_BLAD_MALY ? T("Na pendrivie brakuje miejsca na raport.")
                                        : T("Nie udało się zapisać raportu. Spróbuj innego pendrive'a.");
    default:
        return NULL;
    }
}
