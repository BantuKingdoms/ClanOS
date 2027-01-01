/* C1 Calculator engine: what each key does to the numbers (0.7.1). No drawing, no system calls:
 * the window (main.c) shows its state, the host test (testy/host/test_kalkulator.c) checks it.
 *
 * Like a desk calculator: operations run left to right as they are entered (2 + 3 × 4 = 20), "=" again
 * repeats the last operation, "%" is relative to the first number (200 + 10 % = 220), M+ / M− / MR / MC
 * work on one memory. Numbers are doubles shown with 12 significant digits (0,1 + 0,2 = 0,3). */
#ifndef C1_ENGINE_H
#define C1_ENGINE_H

#include <stddef.h>

#define C1_CALC_DIGITS 12 /* significant digits shown (and the most a number may be typed with) */

/* Keys: '0'..'9', ',' (also '.'), '+', '-', '*', '/', '=', '%', and: */
enum {
    C1_CK_C = 'C',      /* everything back to 0 (the memory stays) */
    C1_CK_CE = 'E',     /* the number being typed back to 0 */
    C1_CK_BACK = 'B', /* the last digit away */
    C1_CK_SIGN = 'N',   /* ± */
    C1_CK_MC = 'c',
    C1_CK_MR = 'r',
    C1_CK_MPLUS = 'p',
    C1_CK_MMINUS = 'm',
};

struct c1_calculator {
    char entry[24];          /* the number being typed, as typed ("" = none): digits, one ',', a leading '-' */
    double result;           /* the left operand, or the last result */
    char op;                /* the operation waiting for its right operand ('+', '-', '*', '/'), or 0 */
    char last_op;        /* for "=" again */
    double last_arg;
    double memory;
    int has_memory;
    const char *error;       /* a message instead of the number (division by zero …) until the next key */
    char expression[96];     /* the line above the number: "12 + 7 =" */
};

void c1_calc_reset(struct c1_calculator *l);
/* One key; returns 1 if it did something, 0 if it is not a key of the calculator. */
int c1_calc_key(struct c1_calculator *l, int k);
/* The big number: what is being typed (grouped), else the result; or the error message. */
void c1_calc_display(const struct c1_calculator *l, char *buf, size_t n);

#endif
