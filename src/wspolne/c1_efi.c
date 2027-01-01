/* C1 — what a C1-EFI partition holds (see c1_efi.h). */
#include "c1_efi.h"

#include <string.h>

#include "c1_io.h"

static void manifest(int fd, uint64_t off, uint32_t format, struct c1_manifest *m)
{
    uint8_t b[C1_MANIFEST_BAJTY];
    if (c1_czytaj_calosc(fd, b, sizeof b, off) != 0 || c1_manifest_czytaj(b, m) != 0 || m->format != format)
        memset(m, 0, sizeof *m);
}

int c1_efi_czytaj(int fd, uint64_t rozmiar, struct c1_efi *e)
{
    uint8_t b[C1_UKLAD_BAJTY], g[C1_GRUBENV_BAJTY];
    int i;
    memset(e, 0, sizeof *e);
    if (rozmiar >= C1_UKLAD_OFF + C1_UKLAD_BAJTY && c1_czytaj_calosc(fd, b, sizeof b, C1_UKLAD_OFF) == 0 &&
        c1_uklad_czytaj(b, rozmiar, &e->uklad) == 0) {
        e->format = 2;
        e->env_ok = c1_czytaj_calosc(fd, g, sizeof g, e->uklad.grubenv_off) == 0 && c1_grubenv_czytaj(g, &e->env) == 0;
        if (!e->env_ok)
            memset(&e->env, 0, sizeof e->env);
        e->dziala = e->env.slot == 'b' ? 1 : 0; /* GRUB: anything but "b" is "a" */
        for (i = 0; i < 2; i++) {
            manifest(fd, e->uklad.slot_off[i] + c1_slot_man_off(e->uklad.slot_bajty), C1_MANIFEST_SLOT, &e->slot[i]);
            if (e->slot[i].fat_bajty > c1_slot_man_off(e->uklad.slot_bajty)) /* an image over its own manifest */
                memset(&e->slot[i], 0, sizeof e->slot[i]);
        }
        return 0;
    }
    return -1;
}

static int slot_dobry(const struct c1_manifest *m, uint64_t miejsce)
{
    static const struct c1_manifest zaden;
    return m->wersja == 0 && m->format == 0 ? memcmp(m, &zaden, sizeof zaden) == 0
                                            : m->format == C1_MANIFEST_SLOT && c1_manifest_dobry(m) && m->fat_bajty <= miejsce;
}

int c1_efi_dobre(const struct c1_efi *e, uint64_t rozmiar)
{
    return e->format == 2 && c1_uklad_dobry(&e->uklad, rozmiar) && (e->env_ok == 0 || e->env_ok == 1) &&
           c1_grubenv_dobry(&e->env) && e->dziala == (e->env.slot == 'b' ? 1 : 0) &&
           slot_dobry(&e->slot[0], c1_slot_man_off(e->uklad.slot_bajty)) &&
           slot_dobry(&e->slot[1], c1_slot_man_off(e->uklad.slot_bajty));
}

const struct c1_manifest *c1_efi_dziala(const struct c1_efi *e)
{
    static const struct c1_manifest zaden;
    return e->format == 2 ? &e->slot[e->dziala] : &zaden;
}
