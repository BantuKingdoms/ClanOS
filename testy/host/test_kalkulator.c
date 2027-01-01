/* Host test of the Kalkulator's engine and the toolkit's number formatting (0.7.1): what the owner sees
 * after a sequence of keys, as a desk calculator does it. */
#include <string.h>

#include "c1_komunikat.h"
#include "c1_liczba.h"
#include "c1_test_host.h"
#include "engine.h"

/* Presses `klawisze` (one char per key) on a fresh calculator; the display must read `oczekiwany`. */
static int compute(const char *klawisze, const char *oczekiwany)
{
    struct c1_calculator l;
    char w[64];
    memset(&l, 0, sizeof l);
    c1_calc_reset(&l);
    for (; *klawisze != '\0'; klawisze++)
        c1_calc_key(&l, *klawisze);
    c1_calc_display(&l, w, sizeof w);
    if (strcmp(w, oczekiwany) != 0)
        fprintf(stderr, "  oczekiwano „%s”, jest „%s”\n", oczekiwany, w);
    return strcmp(w, oczekiwany) == 0;
}

static int text(double v, const char *oczekiwany)
{
    char w[64];
    c1_liczba(v, 12, 1, w, sizeof w);
    if (strcmp(w, oczekiwany) != 0)
        fprintf(stderr, "  %.17g: oczekiwano „%s”, jest „%s”\n", v, oczekiwany, w);
    return strcmp(w, oczekiwany) == 0;
}

int main(void)
{
    char t[64];

    /* typing */
    EXPECT(compute("", "0"));
    EXPECT(compute("007", "7"));
    EXPECT(compute("1234567", "1 234 567"));
    EXPECT(compute("3,50", "3,50"));         /* the zero the user typed stays while typing */
    EXPECT(compute(",5", "0,5"));
    EXPECT(compute("1,2,3", "1,23"));        /* one comma */
    EXPECT(compute("1234567890123456", "123 456 789 012")); /* at most 12 digits */
    EXPECT(compute("123B", "12"));
    EXPECT(compute("5N", "-5"));
    EXPECT(compute("5NN", "5"));
    /* arithmetic, left to right like a desk calculator */
    EXPECT(compute("2+3=", "5"));
    EXPECT(compute("2+3*4=", "20"));
    EXPECT(compute("10-4-3=", "3"));
    EXPECT(compute("7/2=", "3,5"));
    EXPECT(compute("0,1+0,2=", "0,3"));      /* no 0,30000000000000004 */
    EXPECT(compute("1/3=", "0,333333333333"));
    EXPECT(compute("2*3=", "6"));
    EXPECT(compute("2+=", "4"));             /* "a + =" uses a again */
    EXPECT(compute("2+3==", "8"));           /* "=" again repeats + 3 */
    EXPECT(compute("2+3=4", "4"));           /* a digit after "=" starts anew */
    EXPECT(compute("2+3=*2=", "10"));        /* an operation after "=" goes on with the result */
    EXPECT(compute("2+-3=", "-1"));          /* the second operation replaces the first */
    EXPECT(compute("999999999999*999999999999=", "9,99999999998e23"));
    EXPECT(compute("5N*3=", "-15"));
    /* errors: shown until the next key, C starts again */
    EXPECT(compute("5/0=", "Cannot divide by zero"));
    EXPECT(compute("5/0=C", "0"));
    EXPECT(compute("5/0=7", "7"));
    EXPECT(compute("1000000000000*1000000000000=*1000000000000=*1000000000000=*1000000000000=*1000000000000=*"
                "1000000000000=*1000000000000=*1000000000000=*1000000000000=",
                "Result out of range"));
    /* percent: of the first number for + and −, a fraction for × and ÷ and alone */
    EXPECT(compute("200+10%=", "220"));
    EXPECT(compute("200-10%=", "180"));
    EXPECT(compute("200*10%=", "20"));
    EXPECT(compute("50%", "0,5"));
    /* memory */
    EXPECT(compute("5p3pr", "8"));           /* M+ 5, M+ 3, MR */
    EXPECT(compute("5p2mr", "3"));
    EXPECT(compute("5pcr", "5"));            /* MC: MR has nothing to give, the 5 stays */
    EXPECT(compute("5pC9r", "5"));           /* C keeps the memory */
    EXPECT(compute("5p+r=", "10"));
    /* CE: only the number being typed */
    EXPECT(compute("8+3E5=", "13"));

    /* the toolkit's formatting */
    EXPECT(text(0, "0") && text(-0.0, "0") && text(1234.5, "1 234,5") && text(-1234567.25, "-1 234 567,25"));
    EXPECT(text(1e15, "1e15") && text(1.5e-10, "1,5e-10") && text(0.000000123, "0,000000123"));
    EXPECT(text(123456789012.0, "123 456 789 012"));
    c1_liczba(1234.5, 12, 0, t, sizeof t);
    EXPECT(strcmp(t, "1234,5") == 0);
    EXPECT(c1_liczba(1.0 / 0.0, 12, 1, t, sizeof t) == -1 && strcmp(t, "?") == 0);
    c1_dziesietne(t, sizeof t, 126);
    EXPECT(strcmp(t, "12,6") == 0);
    c1_dziesietne(t, sizeof t, -5);
    EXPECT(strcmp(t, "-0,5") == 0);
    c1_minuty(t, sizeof t, 200);
    EXPECT(strcmp(t, "3 h 20 min") == 0);
    c1_minuty(t, sizeof t, 45);
    EXPECT(strcmp(t, "45 min") == 0);
    /* battery state words: every C1_BAT_* has its own, anything else is "unknown" (data from a channel) */
    EXPECT(strcmp(c1_bateria_stan(C1_BAT_NIEZNANY), "Stan nieznany") == 0);
    EXPECT(strcmp(c1_bateria_stan(C1_BAT_ROZLADOWANIE), "Na baterii") == 0);
    EXPECT(strcmp(c1_bateria_stan(C1_BAT_LADOWANIE), "Ładowanie") == 0);
    EXPECT(strcmp(c1_bateria_stan(C1_BAT_PELNA), "Naładowana") == 0);
    EXPECT(strcmp(c1_bateria_stan(C1_BAT_NIE_LADUJE), "Zasilacz podłączony, nie ładuje") == 0);
    EXPECT(strcmp(c1_bateria_stan(C1_BAT_STAN_MAKS + 1), "Stan nieznany") == 0);
    EXPECT(strcmp(c1_bateria_stan(-1), "Stan nieznany") == 0);

    return C1_TEST_KONIEC("test_kalkulator");
}
