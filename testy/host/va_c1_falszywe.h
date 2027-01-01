/* C1 — the host test of the zone's VA driver: what the fake C1 (va_c1_falszywe.c) saw and answered. */
#ifndef C1_VA_C1_FALSZYWE_H
#define C1_VA_C1_FALSZYWE_H

#include "sterownik.h"

struct falsz {
    struct c1_filmy_zbior zbior;   /* the capset the test gives the driver */
    int bez_pamieci;               /* no buffer of the card (the zone's limit) */
    int odmow_pobrania;            /* C1_KF_POBIERZ: the decoder is gone */
    int konteksty, buforow;        /* film contexts open, buffers alive */
    int klatki, pobrane;           /* pictures C1 accepted, frames written into buffers */
    int polecenia[8];              /* by C1_KF_* */
    int ostatni;                   /* the last answer */
    uint8_t prosba[1u << 20];      /* the last request (its first MiB) */
    uint32_t prosba_dl;
};
extern struct falsz falsz;

#endif
