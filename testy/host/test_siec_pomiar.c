/* Test (host): the network in Zasoby — counters → KiB/s, ‰ of the link (c1_siec_pomiar.h, 0.24.0). */
#include "c1_siec_pomiar.h"
#include "c1_test_host.h"

int main(void)
{
    EXPECT(c1_siec_kibs(0, 1024, 1.0) == 1);
    EXPECT(c1_siec_kibs(1000, 1000 + 10 * 1024, 2.0) == 5);
    EXPECT(c1_siec_kibs(5000, 4000, 1.0) == 0); /* the counter went back: the card came again */
    EXPECT(c1_siec_kibs(0, 1024, 0.0) == 0 && c1_siec_kibs(0, 1024, -1.0) == 0);
    EXPECT(c1_siec_kibs(0, UINT64_MAX, 1.0) == C1_SIEC_KIBS_MAKS);
    EXPECT(c1_siec_kibs(0, 0, 1.0) == 0);
    /* 100 Mb/s = 12 207 KiB/s: half of it is 500 ‰; the busier way counts */
    EXPECT(c1_siec_promile(6104, 10, 100) == 500);
    EXPECT(c1_siec_promile(10, 6104, 100) == 500);
    EXPECT(c1_siec_promile(0, 0, 1000) == 0);
    EXPECT(c1_siec_promile(C1_SIEC_KIBS_MAKS, 0, 1) == 1000); /* never above the whole link */
    EXPECT(c1_siec_promile(100, 100, 0) == -1 && c1_siec_promile(100, 100, -1) == -1); /* speed unknown */
    EXPECT(c1_siec_promile(1, 0, 800000) == 0); /* a trickle on a fast link: 0 ‰ */
    return C1_TEST_KONIEC("test_siec_pomiar");
}
