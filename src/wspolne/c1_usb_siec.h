/* C1 — network cards on USB, as nadzorca sees them in sysfs (0.32.3, ADR 0130): which device is a network card that no
 * driver took (Ustawienia → Sieć says so instead of nothing), which "driver CD" is really a Wi-Fi card and how it is told
 * to be one, and which of several Wi-Fi cards C1 uses. Pure: no I/O; nadzorca reads and writes (siec_usb.c, wifi_karty.c),
 * test_usb_siec checks this. */
#ifndef C1_USB_SIEC_H
#define C1_USB_SIEC_H

#include <stddef.h>
#include <stdint.h>

#define C1_USB_INTERFEJSY_MAKS 16

/* One USB device: its class, its product text (as the device says it — never shown, never logged; NULL: none) and its
 * interfaces. A number sysfs did not give is -1. */
struct c1_usb_urzadzenie {
    int klasa;
    const char *produkt;
    int n;
    struct {
        int klasa, podklasa, protokol;
        int sterownik; /* 1: a driver of the kernel has it */
        int siec;      /* 1: a network interface of the kernel came out of it */
    } i[C1_USB_INTERFEJSY_MAKS];
};

/* C1_SIEC_WIFI or C1_SIEC_PRZEWODOWA (c1_siec.h): a network card without a driver; 0: not a network card, or it works. */
int c1_usb_siec_bez_sterownika(const struct c1_usb_urzadzenie *u);

/* 1: `id` (idVendor << 16 | idProduct) is a Wi-Fi card that shows its Windows drivers on a CD first. The ids: the kernel's
 * drivers/usb/storage/unusual_devs.h and usb-modeswitch-data 20251207 ("StandardEject=1", Wi-Fi cards). */
int c1_usb_plyta(uint32_t id);

/* What makes such a card itself: "allow the medium to be taken out", then "eject" — two commands of USB Mass Storage
 * (Bulk-Only Transport 5.1: 31 bytes). `krok` 0..C1_USB_PLYTA_KROKI-1. */
#define C1_USB_PLYTA_KROKI 2
#define C1_USB_POLECENIE 31
#define C1_USB_ODPOWIEDZ 13
void c1_usb_plyta_polecenie(int krok, uint8_t b[C1_USB_POLECENIE]);

/* The Wi-Fi cards of the computer that join networks. */
struct c1_wifi_kandydat {
    int nr;    /* ifindex, > 0 */
    int usb;
    int zgoda; /* the owner allowed it (every card that is not on USB: 1) */
};
/* Which one C1 uses: a card on USB before the built-in one (who plugs one in wants it: the other is weak or has no driver),
 * then the lowest number; never one without consent. Its index, or -1. */
int c1_wifi_wybor(const struct c1_wifi_kandydat *k, int n);

#endif
