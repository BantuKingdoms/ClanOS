/* C1 nadzorca — kernel device events (uevent over netlink, 0.6.0 / ADR 0019).
 * Instead of looking every few seconds for new input devices, the data partition or a changed
 * battery, nadzorca listens to the kernel: "add@/devices/…\0ACTION=add\0SUBSYSTEM=input\0…".
 * Only messages from the kernel itself are accepted (sender port 0, checked by the caller);
 * the parser is pure (host test + fuzzing). */
#ifndef C1_UEVENT_H
#define C1_UEVENT_H

#include <stddef.h>

enum c1_ue_akcja { C1_UE_INNA = 0, C1_UE_DODANE, C1_UE_USUNIETE, C1_UE_ZMIANA };
enum c1_ue_rodzaj {
    C1_UE_NIEISTOTNE = 0,
    C1_UE_WEJSCIE,
    C1_UE_DYSK,
    C1_UE_ZASILANIE,
    C1_UE_DZWIEK,
    C1_UE_DRM,
    C1_UE_PCI,
    C1_UE_USB,
    C1_UE_SIEC,
    C1_UE_RFKILL,
    C1_UE_PODSWIETLENIE,
};

struct c1_uevent {
    enum c1_ue_akcja akcja;
    enum c1_ue_rodzaj rodzaj;
    char devname[48];   /* DEVNAME (e.g. "input/event3", "sdb2"), "" if none */
    char partname[40];  /* PARTNAME of a partition, "" if none */
    char modalias[256]; /* 0.33.0 (ADR 0134): MODALIAS for hotplug module loading, "" if none */
};

/* Parses one netlink packet of `n` bytes. 0 = a kernel uevent (fields set), -1 = not one
 * (malformed, from udev, too long values, ...). */
int c1_uevent_parsuj(const char *buf, size_t n, struct c1_uevent *u);

#endif
