/* C1 — the zone's connector and its VMM (0.31.0, ADR 0124; the messages: LACZNIK_* in c1_komunikat.h).
 *
 * What a page's connection says before its bytes flow — the SOCKS5 greeting and request — and every answer of a DNS server are
 * read by the zone's connector (src/lacznik), a process of its own without KVM, the guest's memory, its disk or a window. The
 * VMM copies the first bytes of a connection, without looking at them, into the window and gets back one of the answers below;
 * it checks the answer field by field, asks nadzorca for the socket as before and passes the bytes itself — a page's data
 * never goes through this process.
 *
 * The window: C1_STREFA_POLACZENIA_MAKS places of C1_LACZNIK_BAJTY bytes, written by the VMM only. */
#ifndef C1_LACZNIK_WSPOLNY_H
#define C1_LACZNIK_WSPOLNY_H

#include "c1_komunikat.h"

#define C1_LACZNIK_BAJTY 512  /* more than the longest greeting (257) or request (262) */
#define C1_LACZNIK_OKNO ((size_t)C1_STREFA_POLACZENIA_MAKS * C1_LACZNIK_BAJTY)

/* LACZNIK_BAJTY c */
enum { C1_LACZ_ETAP_POWITANIE = 0, C1_LACZ_ETAP_PROSBA = 1 };

/* LACZNIK_ODP b */
enum {
    C1_LACZ_WIECEJ = 1,       /* not whole yet: ask again when more came (c=d=e=0) */
    C1_LACZ_POWITANIE = 2,    /* a good greeting of c bytes */
    C1_LACZ_ZLE_POWITANIE = 3, /* not SOCKS5: "05 FF" and close */
    C1_LACZ_ADRES = 4,        /* a request of c bytes for address d, port e */
    C1_LACZ_NAZWA = 5,        /* the same, the address found in DNS */
    C1_LACZ_POBRANE = 6,      /* a request of c bytes for C1 itself (the download zone's way to the writing program) */
    C1_LACZ_ODMOWA = 7,       /* refused: e=the SOCKS5 code 1..8 */
    C1_LACZ_POZA_LISTA = 8,   /* the zone may not reach it (its row's permissions): "not allowed" */
};
#define C1_LACZ_MAKS 8

#endif
