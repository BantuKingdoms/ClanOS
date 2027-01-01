/* C1 bluetooth — what a device says about itself (eir.h). */
#include "eir.h"

#include <string.h>

#include "bajty.h"
#include "c1_wifi.h"

/* the types of fields (Assigned Numbers, 2.3) */
#define POLE_UUID16_CZESC 0x02
#define POLE_UUID16 0x03
#define POLE_UUID128 0x07 /* and 0x06: some of them */
#define POLE_NAZWA_KROTKA 0x08
#define POLE_NAZWA 0x09
#define POLE_KLASA 0x0D
#define POLE_WYGLAD 0x19

void eir_nazwa(const uint8_t *b, size_t n, char *cel)
{
    uint8_t czysta[C1_WIFI_NAZWA_MAKS];
    size_t dl = 0;
    int m;
    while (dl < n && b[dl] != 0) /* some pad it with zeros */
        dl++;
    if (dl > C1_BT_NAZWA_MAKS) { /* cut at the beginning of a character */
        dl = C1_BT_NAZWA_MAKS;
        while (dl > 0 && (b[dl] & 0xC0) == 0x80)
            dl--;
    }
    m = dl > 0 ? c1_wifi_nazwa_czysta(b, dl, czysta) : 0;
    memset(cel, 0, C1_BT_NAZWA_MAKS + 1);
    if (m > 0 && m <= C1_BT_NAZWA_MAKS)
        memcpy(cel, czysta, (size_t)m);
}

static void usluga(struct eir_opis *o, unsigned uuid)
{
    o->hid |= uuid == 0x1124;
    o->hogp |= uuid == 0x1812;
    o->glosnik |= uuid == 0x110B;
}

static void pole(struct eir_opis *o, uint8_t typ, const uint8_t *d, size_t n)
{
    /* the last 16 bytes of a long number of a service that is a short one: 0000xxxx-0000-1000-8000-00805F9B34FB */
    static const uint8_t ogon[12] = { 0xFB, 0x34, 0x9B, 0x5F, 0x80, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00 };
    switch (typ) {
    case POLE_UUID16_CZESC:
    case POLE_UUID16:
        for (size_t i = 0; i + 2 <= n; i += 2)
            usluga(o, le16(d + i));
        break;
    case POLE_UUID128 - 1:
    case POLE_UUID128:
        for (size_t i = 0; i + 16 <= n; i += 16)
            if (memcmp(d + i, ogon, sizeof ogon) == 0 && d[i + 14] == 0 && d[i + 15] == 0)
                usluga(o, le16(d + i + 12));
        break;
    case POLE_NAZWA_KROTKA:
    case POLE_NAZWA:
        if (typ == POLE_NAZWA || !o->cala_nazwa) {
            eir_nazwa(d, n, o->nazwa);
            o->cala_nazwa = typ == POLE_NAZWA && o->nazwa[0] != '\0';
        }
        break;
    case POLE_KLASA:
        if (n >= 3)
            o->klasa = (uint32_t)d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16;
        break;
    case POLE_WYGLAD:
        if (n >= 2)
            o->wyglad = le16(d);
        break;
    default:
        break;
    }
}

void eir_czytaj(const uint8_t *b, size_t n, struct eir_opis *o)
{
    size_t i = 0;
    memset(o, 0, sizeof *o);
    o->wyglad = -1;
    while (i < n) {
        size_t dl = b[i];
        if (dl == 0 || dl > n - i - 1)
            return;
        pole(o, b[i + 1], b + i + 2, dl - 1);
        i += 1 + dl;
    }
}

/* Low Energy: the appearance (Assigned Numbers, 2.6) — the category in bits 6–15. */
static int z_wygladu(int w)
{
    switch (w >> 6) {
    case 1:
        return C1_BT_R_TELEFON;
    case 2:
    case 0x15: /* tablet */
        return C1_BT_R_KOMPUTER;
    case 0x0F: /* HID: 0x3C1 a keyboard, 0x3C2 a mouse, 0x3C9 a touchpad */
        return w == 0x3C1 ? C1_BT_R_KLAWIATURA : w == 0x3C2 || w == 0x3C9 ? C1_BT_R_MYSZ : C1_BT_R_INNE;
    case 0x21: /* audio sink: a speaker, a soundbar */
        return C1_BT_R_GLOSNIK;
    case 0x25: /* worn on the ear */
        return C1_BT_R_SLUCHAWKI;
    default:
        return C1_BT_R_INNE;
    }
}

static int z_klasy(uint32_t klasa)
{
    unsigned glowna = klasa >> 8 & 0x1F, drobna = klasa >> 2 & 0x3F;
    if (glowna == 1)
        return C1_BT_R_KOMPUTER;
    if (glowna == 2)
        return C1_BT_R_TELEFON;
    if (glowna == 4) /* audio: 1 headset, 2 hands-free, 6 headphones; 5 a speaker, 7 a portable one, 8 car, 10 hi-fi */
        return drobna == 1 || drobna == 2 || drobna == 6 ? C1_BT_R_SLUCHAWKI :
               drobna == 5 || drobna == 7 || drobna == 8 || drobna == 10 || drobna == 0 ? C1_BT_R_GLOSNIK : C1_BT_R_INNE;
    if (glowna == 5) /* a peripheral: bit 4 a keyboard (also with a pointer), bit 5 a pointing device */
        return drobna & 0x10 ? C1_BT_R_KLAWIATURA : drobna & 0x20 ? C1_BT_R_MYSZ : C1_BT_R_INNE;
    return C1_BT_R_INNE;
}

int eir_rodzaj(const struct eir_opis *o, int *obslugiwane)
{
    int r = o->klasa != 0 ? z_klasy(o->klasa) : C1_BT_R_INNE;
    if (r == C1_BT_R_INNE && o->wyglad >= 0)
        r = z_wygladu(o->wyglad);
    if (r == C1_BT_R_INNE && o->glosnik)
        r = C1_BT_R_GLOSNIK;
    /* a phone or a computer can play C1's sound too, but nobody means that: only what is made for it */
    *obslugiwane = r == C1_BT_R_KLAWIATURA || r == C1_BT_R_MYSZ || ((o->hid || o->hogp) && r == C1_BT_R_INNE) ||
                   r == C1_BT_R_SLUCHAWKI || r == C1_BT_R_GLOSNIK;
    return r;
}
