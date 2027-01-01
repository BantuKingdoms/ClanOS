/* C1 — the families of graphics cards (0.31.5, ADR 0126): ONE table with everything C1 knows of a card by the name of
 * its driver in the kernel. Before, that knowledge lived in nine files (a comparison with "amdgpu" here, a list of
 * drivers there); every part of the way of fast graphics asks this table now:
 *  - nadzorca: which card the zones get (sila), how many files of it the broker of a zone needs (pliki), which card
 *    decodes films (filmy), which ioctls the broker's sandbox lets through (ioctle_karty.h: a list per family), how
 *    Zasoby measure it (pomiar);
 *  - posrednik: the family's file with its requests (rodziny.c: struct rodzina rodzina_<NAME>);
 *  - the VMM: the capset the guest's Mesa reads (gpu_capset.c), the guest's film route;
 *  - ekran: the layer of the card, how the processor reads a zone's buffer.
 *
 * A new card of a family C1 knows needs nothing here (the driver and Mesa know it). A new driver — a row here, then
 * `python3 -I scripts/sprawdz-karty.py` says what is still missing and where (docs/komponenty/szybka-grafika.md, "Jak
 * dodać nową rodzinę kart"); the contract every family keeps is a host test (test_rodziny_kart). A driver whose bridge
 * does not exist yet (Mesa has none) has its row too: C1 then says so in Ustawienia instead of "no card".
 *
 * X(NAME, number, driver, maker, PCI id, bridge, strength, files, context, words, films, layer, reading, measuring):
 *   NAME       C1_POSR_RODZINA_<NAME>, rodzina_<NAME>; number: 1.. without gaps, never changed (it goes in messages)
 *   driver     its name in sysfs (device/driver) and DRM_IOCTL_VERSION; also the name of its files: src/posrednik/<driver>.c,
 *              src/wspolne/c1_posr_<driver>.c
 *   maker      whose cards (for the log), and its PCI vendor id: a card of this maker without a driver in C1 (a card on
 *              the bus alone) is "not yet" too
 *   bridge     MOST: the broker serves it; BEZ: not yet — the columns after it wait for the bridge
 *   strength   of two cards, neither with the screen, the zones get the stronger one
 *   files      WSPOLNY: one file of the card for the whole zone; NA_GOSCIA: one more for every guest context (the guest's
 *              driver gives out the card's addresses itself, so each process needs an address space of its own)
 *   context    VIRTGPU_DRM_CONTEXT_* of Mesa (src/virtio/virtio-gpu/drm_hw.h) in the capset; 0: Mesa has none
 *   words      how many numbers the broker adds after POSR_UMIE for the capset (POSR_CECHY); 0: none
 *   films      how the zone's films reach the card: C1_DROGA_*
 *   layer      1: ekran shows a zone's buffer on the card's own plane (warstwa.c)
 *   reading    before the processor reads a zone's buffer: C1_ODCZYT_*
 *   measuring  Zasoby → Karta graficzna: C1_POMIAR_* */
#ifndef C1_RODZINY_KART_H
#define C1_RODZINY_KART_H

#define C1_RODZINY_KART(X)                                                                                             \
    X(I915, 1, "i915", "Intel", 0x8086, MOST, 1, WSPOLNY, 3, 0, C1_DROGA_DEKODER, 1, C1_ODCZYT_SYNC, C1_POMIAR_SEN)    \
    X(AMDGPU, 2, "amdgpu", "AMD", 0x1002, MOST, 2, NA_GOSCIA, 2, 1, C1_DROGA_MOST, 1, C1_ODCZYT_PLOT, C1_POMIAR_PRACA) \
    X(XE, 3, "xe", "Intel", 0x8086, BEZ, 1, NA_GOSCIA, 0, 0, C1_DROGA_PROCESOR, 0, C1_ODCZYT_SYNC, C1_POMIAR_BRAK)     \
    X(NOUVEAU, 4, "nouveau", "NVIDIA", 0x10de, BEZ, 2, NA_GOSCIA, 0, 0, C1_DROGA_PROCESOR, 0, C1_ODCZYT_SYNC, C1_POMIAR_BRAK)

#define C1_X_RODZINA_NR(n, nr, ...) C1_POSR_RODZINA_##n = nr,
enum c1_posr_rodzina { C1_RODZINY_KART(C1_X_RODZINA_NR) };
#define C1_X_RODZINA_LICZ(...) +1
enum { C1_POSR_RODZINA_MAKS = 0 C1_RODZINY_KART(C1_X_RODZINA_LICZ) }; /* numbered 1..MAKS (c1_rodziny_kart.c) */

/* The bridge and the files in the table are words, so that a macro can choose by them (rodziny.c, ioctle_karty.h). */
enum { C1_KARTY_BEZ = 0, C1_KARTY_MOST = 1 };
enum { C1_KARTY_WSPOLNY = 0, C1_KARTY_NA_GOSCIA = 1 };

/* How films reach the card — also the guest's word (c1.filmy=N in its kernel's line; 0: none). */
enum c1_droga_filmow {
    C1_DROGA_PROCESOR = 0, /* they do not: the processor decodes */
    C1_DROGA_DEKODER = 1,  /* C1's film decoder (src/filmy: libva + i965), when it knows the card */
    C1_DROGA_MOST = 2,     /* Mesa's VA driver in the zone, through the bridge itself (Radeon's VCN; ADR 0093) */
};
enum c1_odczyt_karty {
    C1_ODCZYT_SYNC = 0, /* DMA_BUF_IOCTL_SYNC, then plain reading (the way of every driver) */
    C1_ODCZYT_PLOT = 1, /* only the end of the drawing waited for (poll), streaming loads: amdgpu's SYNC would move the
                         * buffer out of the card's memory every frame (strefa_bufor.c) */
};
enum c1_pomiar_karty {
    C1_POMIAR_BRAK = 0,  /* C1 cannot measure it: Zasoby say "unknown" */
    C1_POMIAR_SEN = 1,   /* from the time the card slept (i915: RC6) */
    C1_POMIAR_PRACA = 2, /* from the time it worked on the brokers' requests (fdinfo), the clocks of pp_dpm_sclk (amdgpu) */
};

struct c1_rodzina_kart {
    int nr;                 /* C1_POSR_RODZINA_*; 0: no family (a driver the table does not know) */
    const char *sterownik;
    const char *producent;
    unsigned pci;           /* its PCI vendor id */
    int most;               /* the broker serves it */
    int sila;
    int pliki_na_goscia;
    unsigned kontekst;      /* VIRTGPU_DRM_CONTEXT_* */
    int cechy;              /* how many numbers of POSR_CECHY; at most C1_POSR_CECHY_MAKS */
    enum c1_droga_filmow filmy;
    int warstwa;
    enum c1_odczyt_karty odczyt;
    enum c1_pomiar_karty pomiar;
};
#define C1_POSR_CECHY_MAKS 5 /* the numbers a message holds (a..e) */

/* The row of a family's number or of a driver's name. Never NULL: for what the table does not know a row of zeros (no
 * bridge, no layer, the plain reading, not measured) with sterownik and producent "?". */
const struct c1_rodzina_kart *c1_rodzina_kart(int nr);
const struct c1_rodzina_kart *c1_rodzina_sterownika(const char *sterownik);
int c1_producent_kart(unsigned pci); /* 1: a maker of the table */

#endif
