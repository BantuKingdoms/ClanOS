/* libFuzzer harness for the frames of a zone's UDP port (src/wspolne/c1_udp_strefy.c; 0.14.0 step 4, ADR 0071): any
 * bytes from the zone (or from C1). A frame taken fits in the input, has a known type for its direction, a datagram of
 * 1..C1_UDP_DANE_MAKS bytes (ODMOWA: none), a host's address and ports other than 0 — and written again it gives the
 * same bytes. */
#include <stdlib.h>
#include <string.h>

#include "c1_udp_strefy.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static uint8_t b[C1_UDP_RAMKA_MAKS];
    for (int od_strefy = 0; od_strefy < 2; od_strefy++) {
        struct c1_udp_ramka r;
        int n = c1_udp_czytaj(data, size, od_strefy, &r);
        if (n < 0)
            continue;
        if (n == 0) {
            if (size >= C1_UDP_RAMKA_MAKS)
                abort(); /* a whole largest frame is always decided */
            continue;
        }
        if ((size_t)n > size || n != C1_UDP_NAGLOWEK + r.dl || r.port == 0 || r.nasz == 0 ||
            (od_strefy && r.typ != C1_UDP_DANE) || (r.typ == C1_UDP_DANE ? r.dl == 0 || r.dl > C1_UDP_DANE_MAKS : r.dl != 0))
            abort();
        if (c1_udp_zapisz(&r, b, sizeof b) != (size_t)n || memcmp(b, data, (size_t)n) != 0)
            abort();
    }
    return 0;
}
