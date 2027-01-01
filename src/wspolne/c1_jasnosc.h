/* C1 — the screen's brightness (0.23.0, ADR 0092): pure rules shared by nadzorca (which backlight) and ekran (levels
 * and steps). No system calls: host test testy/host/test_jasnosc.c. */
#ifndef C1_JASNOSC_H
#define C1_JASNOSC_H

#include <stdint.h>

/* The kinds of a backlight (the "type" file of class/backlight): the kernel's order of preference. */
enum c1_podsw_rodzaj { C1_PODSW_NIEZNANY = 0, C1_PODSW_RAW = 1, C1_PODSW_PLATFORM = 2, C1_PODSW_FIRMWARE = 3 };

/* The kind from the text of a "type" file ("raw\n", "platform", "firmware"); C1_PODSW_NIEZNANY for anything else. */
enum c1_podsw_rodzaj c1_podsw_rodzaj(const char *tekst);

/* 1 when the backlight (rodzaj, nazwa) is better than the one chosen so far (rodzaj0, nazwa0; rodzaj0 =
 * C1_PODSW_NIEZNANY: none yet): firmware before platform before raw (as the kernel's acpi_video and the
 * desktops), then the smaller name — the same choice on every start. An unknown kind is never chosen. */
int c1_podsw_lepszy(enum c1_podsw_rodzaj rodzaj, const char *nazwa, enum c1_podsw_rodzaj rodzaj0, const char *nazwa0);

/* The level for `procent` (C1_JASNOSC_MIN..100) of a backlight with the highest level `maks` (1..C1_PODSW_MAKS):
 * rounded, never 0 (a dark screen). */
int32_t c1_jasnosc_poziom(int32_t procent, int32_t maks);

/* The percent of the level `poziom` (0..maks), between C1_JASNOSC_MIN and 100. */
int32_t c1_jasnosc_procent(int32_t poziom, int32_t maks);

/* A brightness key: the next step of 10 % up or down from `procent` (55 → 60 / 50), between C1_JASNOSC_MIN and 100. */
int32_t c1_jasnosc_krok(int32_t procent, int w_gore);

#endif
