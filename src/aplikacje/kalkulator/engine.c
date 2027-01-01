/* C1 Calculator: the engine (see engine.h). */
#include "engine.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c1_jezyk.h"
#include "c1_liczba.h"

static const char *const ERR_DIV_ZERO = TS("Cannot divide by zero");
static const char *const ERR_RANGE = TS("Result out of range");

void c1_calc_reset(struct c1_calculator *l)
{
    double memory = l->memory;
    int had = l->has_memory;
    memset(l, 0, sizeof *l);
    l->memory = memory;
    l->has_memory = had;
}

static double entry_value(const char *w)
{
    char t[sizeof((struct c1_calculator *)0)->entry];
    size_t i;
    for (i = 0; w[i] != '\0' && i + 1 < sizeof t; i++)
        t[i] = w[i] == ',' ? '.' : w[i];
    t[i] = '\0';
    return t[0] == '\0' || strcmp(t, "-") == 0 ? 0 : strtod(t, NULL);
}

/* The number on the display as a value: what is typed, else the result. */
static double current(const struct c1_calculator *l)
{
    return l->entry[0] != '\0' ? entry_value(l->entry) : l->result;
}

/* `v` as a typed number (no groups), so that typing may go on after %, MR or ±. */
static void to_entry(struct c1_calculator *l, double v)
{
    char *comma;
    c1_liczba(v, C1_CALC_DIGITS, 0, l->entry, sizeof l->entry);
    if ((comma = strchr(l->entry, c1_znak_dziesietny())) != NULL)
        *comma = ','; /* what is typed keeps a comma in both languages (0.28.0): the display writes the sign */
    if (strchr(l->entry, 'e') != NULL) /* too big to edit digit by digit: keep it as a result */
        l->entry[0] = '\0', l->result = v;
}

static const char *op_sign(char op)
{
    return op == '+' ? "+" : op == '-' ? "−" : op == '*' ? "×" : "÷";
}

/* a op b, or sets the error; returns 0 on an error */
static int compute(struct c1_calculator *l, double a, char op, double b, double *w)
{
    if (op == '/' && b == 0) {
        l->error = ERR_DIV_ZERO;
        return 0;
    }
    *w = op == '+' ? a + b : op == '-' ? a - b : op == '*' ? a * b : a / b;
    if (!isfinite(*w) || fabs(*w) >= 1e100) {
        l->error = ERR_RANGE;
        return 0;
    }
    if (fabs(*w) < 1e-100)
        *w = 0;
    return 1;
}

static void set_expression(struct c1_calculator *l, double a, char op, double b, int final)
{
    char x[40], y[40];
    c1_liczba(a, C1_CALC_DIGITS, 1, x, sizeof x);
    if (op == 0) {
        snprintf(l->expression, sizeof l->expression, "%s =", x);
        return;
    }
    if (!final) {
        snprintf(l->expression, sizeof l->expression, "%s %s", x, op_sign(op));
        return;
    }
    c1_liczba(b, C1_CALC_DIGITS, 1, y, sizeof y);
    snprintf(l->expression, sizeof l->expression, "%s %s %s =", x, op_sign(op), y);
}

static int entry_digits(const char *w)
{
    int n = 0;
    for (; *w != '\0'; w++)
        n += *w >= '0' && *w <= '9';
    return n;
}

static void add_digit(struct c1_calculator *l, char c)
{
    size_t d = strlen(l->entry);
    if (entry_digits(l->entry) >= C1_CALC_DIGITS || d + 2 > sizeof l->entry)
        return;
    if (strcmp(l->entry, "0") == 0 || strcmp(l->entry, "-0") == 0)
        d--; /* no leading zeros: "0" then 7 is "7" */
    l->entry[d] = c;
    l->entry[d + 1] = '\0';
}

static void add_comma(struct c1_calculator *l)
{
    size_t d = strlen(l->entry);
    if (strchr(l->entry, ',') != NULL || d + 3 > sizeof l->entry)
        return;
    if (d == 0 || strcmp(l->entry, "-") == 0)
        l->entry[d++] = '0';
    l->entry[d] = ',';
    l->entry[d + 1] = '\0';
}

static void operation(struct c1_calculator *l, char op)
{
    if (l->entry[0] != '\0') {
        double b = entry_value(l->entry), w = b;
        if (l->op != 0 && !compute(l, l->result, l->op, b, &w))
            return;
        l->result = w;
        l->entry[0] = '\0';
    }
    l->op = op; /* an operation right after another one replaces it */
    set_expression(l, l->result, op, 0, 0);
}

static void equals(struct c1_calculator *l)
{
    double w;
    if (l->op != 0) {
        double b = l->entry[0] != '\0' ? entry_value(l->entry) : l->result; /* "5 × =" squares */
        if (!compute(l, l->result, l->op, b, &w))
            return;
        set_expression(l, l->result, l->op, b, 1);
        l->last_op = l->op;
        l->last_arg = b;
        l->op = 0;
    } else if (l->last_op != 0) { /* "=" again: the last operation on the result */
        double a = current(l);
        if (!compute(l, a, l->last_op, l->last_arg, &w))
            return;
        set_expression(l, a, l->last_op, l->last_arg, 1);
    } else {
        w = current(l);
        set_expression(l, w, 0, 0, 1);
    }
    l->result = w;
    l->entry[0] = '\0';
}

static void percent(struct c1_calculator *l)
{
    double v = current(l);
    /* 200 + 10 % = 220: a part of the first number; 200 × 10 % = 20: a fraction */
    to_entry(l, l->op == '+' || l->op == '-' ? l->result * v / 100 : v / 100);
}

static void flip_sign(struct c1_calculator *l)
{
    if (l->entry[0] == '\0') {
        to_entry(l, -l->result);
        if (l->entry[0] == '\0')
            return;
    } else if (l->entry[0] == '-') {
        memmove(l->entry, l->entry + 1, strlen(l->entry));
    } else if (strlen(l->entry) + 2 <= sizeof l->entry) {
        memmove(l->entry + 1, l->entry, strlen(l->entry) + 1);
        l->entry[0] = '-';
    }
}

int c1_calc_key(struct c1_calculator *l, int k)
{
    if (k == '.')
        k = ',';
    if (l->error != NULL) { /* after an error only C starts again (any key does: like C, then the key) */
        c1_calc_reset(l);
        if (k == C1_CK_C || k == C1_CK_CE)
            return 1;
    }
    if (k >= '0' && k <= '9') {
        if (l->entry[0] == '\0' && l->op == 0) /* a new number after "=": a new calculation */
            l->last_op = 0, l->expression[0] = '\0';
        add_digit(l, (char)k);
    } else if (k == ',') {
        add_comma(l);
    } else if (k == '+' || k == '-' || k == '*' || k == '/') {
        operation(l, (char)k);
    } else if (k == '=') {
        equals(l);
    } else if (k == '%') {
        percent(l);
    } else if (k == C1_CK_SIGN) {
        flip_sign(l);
    } else if (k == C1_CK_BACK) {
        size_t d = strlen(l->entry);
        if (d > 0)
            l->entry[d - 1] = '\0';
        if (strcmp(l->entry, "-") == 0)
            l->entry[0] = '\0';
    } else if (k == C1_CK_CE) {
        l->entry[0] = '\0';
    } else if (k == C1_CK_C) {
        c1_calc_reset(l);
    } else if (k == C1_CK_MC) {
        l->memory = 0;
        l->has_memory = 0;
    } else if (k == C1_CK_MR) {
        if (l->has_memory)
            to_entry(l, l->memory);
    } else if (k == C1_CK_MPLUS || k == C1_CK_MMINUS) {
        double v = current(l);
        l->memory += k == C1_CK_MPLUS ? v : -v;
        l->has_memory = 1;
        if (l->entry[0] != '\0') { /* like "=" for the typed number: the next digit starts a new one */
            l->result = v;
            l->entry[0] = '\0';
        }
    } else {
        return 0;
    }
    return 1;
}

void c1_calc_display(const struct c1_calculator *l, char *buf, size_t n)
{
    if (l->error != NULL) {
        snprintf(buf, n, "%s", c1_t(l->error));
    } else if (l->entry[0] != '\0') {
        /* as typed, grouped: "1 234,50" keeps the zero the user typed */
        char t[48];
        const char *comma = strchr(l->entry, ',');
        size_t whole = comma != NULL ? (size_t)(comma - l->entry) : strlen(l->entry);
        size_t start = l->entry[0] == '-', i, w = 0;
        for (i = 0; i < start; i++)
            t[w++] = '-';
        for (i = start; i < whole && w + 2 < sizeof t; i++) {
            if (i > start && (whole - i) % 3 == 0)
                t[w++] = c1_znak_tysiecy();
            t[w++] = l->entry[i];
        }
        snprintf(t + w, sizeof t - w, "%s", comma != NULL ? comma : "");
        if (comma != NULL)
            t[w] = c1_znak_dziesietny();
        if (strcmp(t, "-") == 0)
            snprintf(t, sizeof t, "-0");
        snprintf(buf, n, "%s", t);
    } else {
        c1_liczba(l->result, C1_CALC_DIGITS, 1, buf, n);
    }
}
