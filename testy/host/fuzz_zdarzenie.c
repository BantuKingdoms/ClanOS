/* libFuzzer harness for the input event protocol (Makefile: fuzz). Every accepted message must
 * satisfy the protocol invariants; rejected ones must leave the output zeroed. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "c1_zdarzenie.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct c1_zdarzenie z, zero;
    memset(&zero, 0, sizeof zero);
    if (c1_zdarzenie_sprawdz(data, size, &z) != 0) {
        if (memcmp(&z, &zero, sizeof z) != 0)
            abort();
        return 0;
    }
    if (size != sizeof z || z.wersja != C1_ZDARZENIE_WERSJA || z.dlugosc != sizeof z || z.zarezerwowane != 0)
        abort();
    if (z.typ == C1_ZD_PRZEWIJANIE) {
        if (z.dx < -C1_ZD_PRZEWIN_MAX || z.dx > C1_ZD_PRZEWIN_MAX || z.dy < -C1_ZD_PRZEWIN_MAX ||
            z.dy > C1_ZD_PRZEWIN_MAX || (z.dx == 0 && z.dy == 0) || (z.kod != C1_ZD_KOLKO && z.kod != C1_ZD_TOUCHPAD))
            abort();
        return 0;
    }
    if (z.typ < C1_ZD_KLAWISZ || z.typ > C1_ZD_TYP_MAX)
        abort();
    if (z.typ == C1_ZD_SZCZYPANIE && (z.wartosc < C1_ZD_SKALA_MIN || z.wartosc > C1_ZD_SKALA_MAX))
        abort(); /* the receivers divide by it */
    if (z.typ == C1_ZD_POLOZENIE && (z.dx < 0 || z.dy < 0))
        abort(); /* a place on the screen */
    if (z.typ == C1_ZD_PALCE || z.typ == C1_ZD_POLOZENIE)
        return 0;
    if (z.typ != C1_ZD_RUCH && (z.dx < 0 || z.dx > 1 || z.dy != 0))
        abort();
    if (z.dx < -C1_ZD_RUCH_MAX * C1_ZD_CZESC || z.dx > C1_ZD_RUCH_MAX * C1_ZD_CZESC ||
        z.dy < -C1_ZD_RUCH_MAX * C1_ZD_CZESC || z.dy > C1_ZD_RUCH_MAX * C1_ZD_CZESC)
        abort();
    return 0;
}
