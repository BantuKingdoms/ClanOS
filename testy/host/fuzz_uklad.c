/* libFuzzer harness for the C1-EFI layout block and GRUB's environment block: arbitrary bytes. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "c1_uklad.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    uint8_t b[C1_UKLAD_BAJTY], e[C1_GRUBENV_BAJTY], e2[C1_GRUBENV_BAJTY];
    struct c1_uklad u;
    struct c1_grubenv g, h;
    if (size < C1_GRUBENV_BAJTY)
        return 0;
    memcpy(b, data, sizeof b);
    if (c1_uklad_czytaj(b, 4096ull << 20, &u) == 0 &&
        (u.slot_bajty < C1_SLOT_MIN || u.slot_bajty > C1_SLOT_MAKS || u.slot_bajty % C1_SLOT_MIB != 0 || u.slot_off[0] + u.slot_bajty > u.fat_bajty ||
         u.slot_off[1] + u.slot_bajty > u.fat_bajty || u.grubenv_off + C1_GRUBENV_BAJTY > u.fat_bajty))
        abort();
    memcpy(e, data, sizeof e);
    if (c1_grubenv_czytaj(e, &g) == 0) {
        c1_grubenv_zbuduj(&g, e2); /* what we would write back reads as the same */
        if (c1_grubenv_czytaj(e2, &h) != 0 || memcmp(&g, &h, sizeof g) != 0)
            abort();
    }
    return 0;
}
