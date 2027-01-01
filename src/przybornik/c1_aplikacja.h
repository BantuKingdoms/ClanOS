/* C1 przybornik — skeleton of a native application with one window (ADR 0008): connects to ekran,
 * draws the frame (title, minimise, close), handles dragging by the title bar, focus and the theme,
 * and calls the application's callbacks for the content. */
#ifndef C1_APLIKACJA_H
#define C1_APLIKACJA_H

#include "c1_klient.h"
#include "c1_okno.h"

#define C1_APL_KANALY 9

struct c1_apl {
    const char *tag;
    int numer;          /* C1_APL_* (c1_uslugi.h): the title comes from the list of applications */
    /* the window: the application says how large it wants it; the skeleton cuts it where the screen has no such room
     * (0.30.2), before the first drawing and after a new scale */
    int32_t szer, wys;
    int elastyczne;     /* 0.30.2: 1: the content is laid out from szer and wys, so the window may be made to stand between
                         * the bars; 0: only as low as ekran takes a window, what does not fit is not seen */
    int w_powitaniu;    /* 0.28.0 (ADR 0101): 1: in the place of the welcome screen's card — centred, never moved, no
                         * "minimise" (URUCHOM b, the argument "powitanie") */
    /* content: draw below the title bar (the frame is already drawn) */
    void (*rysuj)(struct c1_obraz *o, const struct c1_motyw *m);
    /* pointer in window coordinates (only in the content area), key events */
    void (*wskaznik)(int rodzaj, int32_t x, int32_t y, int przycisk);
    void (*klawisz)(unsigned kod, int wartosc, unsigned mody);
    /* 0.10.0 step 4: the wheel or two fingers over the content (x, y as above), also when the window has no focus;
     * dx, dy in 1/C1_PRZEWIN_ZABEK of a notch, dy > 0: further down (c1_przewin_wiersze: rows). NULL: nothing scrolls */
    void (*przewin)(int32_t x, int32_t y, int32_t dx, int32_t dy);
    int zrodlo_przewijania; /* 0.30.0, during przewin: C1_PRZEWIN_KOLKO or C1_PRZEWIN_TOUCHPAD */
    /* 0.30.0 (ADR 0115): two fingers of a touchpad apart or together over the content: C1_SZCZYP_*, the scale since the
     * start × C1_SZCZYP_JEDEN; NULL: the window does not zoom */
    void (*szczypanie)(int faza, int32_t x, int32_t y, int32_t skala);
    /* called once every loop; returns the time in ms until it wants to be called again (-1: no timer) */
    int (*zegar)(void);
    /* 0.11.0 step 5: the clipboard — Ctrl+V (or c1_apl_wklej) asks ekran, the text comes here (valid UTF-8, 1..1 MiB,
     * no NUL); NULL: the window takes no text (Ctrl+V goes to klawisz) */
    void (*wklej)(const char *t, size_t n);
    /* 0.11.0 step 4: any other message from ekran for this window (UPUSZCZANIE*, PRZECIAGANIE_*); NULL: ignored */
    void (*inne)(const struct c1_komunikat *m);
    /* called right before the window closes (its × button, or "Zamknij okno" on the bottom bar — 0.7.5) */
    void (*zamykanie)(void);
    /* channels from nadzorca (fd 4, 5 …): called when there is something to read; fd -1 = none. The skeleton
     * makes them non-blocking; a channel that does not exist (fcntl fails) is set to -1. */
    struct {
        int fd;
        void (*dane)(void);
    } kanaly[C1_APL_KANALY];
    /* set by the skeleton */
    int32_t chce_szer, chce_wys; /* szer and wys as the application said */
    const char *tytul;
    struct c1_klient k;
    struct c1_powierzchnia okno;
    int aktywne, najechany, wcisniety;
    unsigned mody; /* C1_MOD_* held at the latest pointer event (0.8.2 step 6: Ctrl+click, Shift+click) */
};

/* Starts the application: zero-initialised kanaly[] entries are ignored (fd 0 is never a channel). */
_Noreturn void c1_apl_uruchom(struct c1_apl *a);
void c1_apl_odswiez(struct c1_apl *a); /* redraw at the next opportunity */
_Noreturn void c1_apl_zamknij(struct c1_apl *a); /* the window closes itself (0.28.0: "Wróć" in the welcome screen) */
/* 0.11.0 step 5: Ctrl+C / "Kopiuj" — text t (n bytes) into the clipboard (ekran takes it only right after the user's
 * key or press in this window); "Wklej" from a menu — as Ctrl+V. */
void c1_apl_kopiuj(struct c1_apl *a, const char *t, size_t n);
void c1_apl_wklej(struct c1_apl *a);

#endif
