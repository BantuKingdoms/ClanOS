/* C1 przybornik — local time and selectable time zones without a time zone database (ADR 0008).
 * The hardware clock is read as UTC (kernel RTC_HCTOSYS). Each row of C1_MIASTA gives a fixed standard offset, one of a
 * few summer time rules, its permanent number (nr, saved in skarbiec; 0 = Warsaw, the default), its IANA name (for
 * Chromium/Firefox ICU in micro-VMs), and its POSIX TZ string (for glibc apps in micro-VMs). Pure date math. */
#ifndef C1_CZAS_H
#define C1_CZAS_H

#include <stddef.h>
#include <stdint.h>

struct c1_data {
    int rok, miesiac, dzien;      /* miesiac 1..12 */
    int godzina, minuta, sekunda;
    int dzien_tygodnia;           /* 0 = niedziela */
    int letni;                    /* 1 = summer time */
};

void c1_czas_warszawa(int64_t utc, struct c1_data *d);

/* The summer time rules of C1_MIASTA (each switch at the legal hour of its country). */
enum c1_letni { C1_LETNI_BRAK = 0, C1_LETNI_UE, C1_LETNI_USA, C1_LETNI_AUSTRALIA, C1_LETNI_NZ };
/* Time zones (also used by Zegar's second clock), west to east: X(key — kept in skarbiec and kernel cmdline, never
 * changes; the name shown; permanent nr 0..C1_STREFY_CZASU_MAKS; standard offset from UTC in minutes; C1_LETNI_*; IANA
 * zone name; POSIX TZ string). A new zone is one row (only letters the interface's font has). */
#define C1_MIASTA(X)                                                                                                  \
    X("pago-pago", "Pago Pago", 19, -660, BRAK, "Pacific/Pago_Pago", "SST11")                                         \
    X("honolulu", "Honolulu", 1, -600, BRAK, "Pacific/Honolulu", "HST10")                                             \
    X("anchorage", "Anchorage", 20, -540, USA, "America/Anchorage", "AKST9AKDT,M3.2.0,M11.1.0")                       \
    X("los-angeles", "Los Angeles", 2, -480, USA, "America/Los_Angeles", "PST8PDT,M3.2.0,M11.1.0")                    \
    X("denver", "Denver", 3, -420, USA, "America/Denver", "MST7MDT,M3.2.0,M11.1.0")                                   \
    X("phoenix", "Phoenix", 21, -420, BRAK, "America/Phoenix", "MST7")                                                \
    X("chicago", "Chicago", 4, -360, USA, "America/Chicago", "CST6CDT,M3.2.0,M11.1.0")                                \
    X("meksyk", "Meksyk", 22, -360, BRAK, "America/Mexico_City", "CST6")                                              \
    X("nowy-jork", "Nowy Jork", 5, -300, USA, "America/New_York", "EST5EDT,M3.2.0,M11.1.0")                           \
    X("bogota", "Bogota", 23, -300, BRAK, "America/Bogota", "COT5")                                                   \
    X("halifax", "Halifax", 24, -240, USA, "America/Halifax", "AST4ADT,M3.2.0,M11.1.0")                               \
    X("manaus", "Manaus", 25, -240, BRAK, "America/Manaus", "AMT4")                                                   \
    X("rio", "Rio de Janeiro", 6, -180, BRAK, "America/Sao_Paulo", "BRT3")                                            \
    X("buenos-aires", "Buenos Aires", 26, -180, BRAK, "America/Argentina/Buenos_Aires", "ART3")                       \
    X("azory", "Azory", 27, -60, UE, "Atlantic/Azores", "AZOT1AZOST,M3.5.0/0,M10.5.0/1")                              \
    X("utc", "Czas uniwersalny (UTC)", 7, 0, BRAK, "UTC", "UTC0")                                                     \
    X("londyn", "Londyn", 8, 0, UE, "Europe/London", "GMT0BST,M3.5.0/1,M10.5.0")                                      \
    X("warszawa", "Warszawa", 0, 60, UE, "Europe/Warsaw", "CET-1CEST,M3.5.0,M10.5.0/3")                               \
    X("lagos", "Lagos", 28, 60, BRAK, "Africa/Lagos", "WAT-1")                                                        \
    X("kijow", "Kijów", 9, 120, UE, "Europe/Kyiv", "EET-2EEST,M3.5.0/3,M10.5.0/4")                                    \
    X("johannesburg", "Johannesburg", 29, 120, BRAK, "Africa/Johannesburg", "SAST-2")                                 \
    X("stambul", "Stambuł", 10, 180, BRAK, "Europe/Istanbul", "TRT-3")                                                \
    X("moskwa", "Moskwa", 11, 180, BRAK, "Europe/Moscow", "MSK-3")                                                    \
    X("dubaj", "Dubaj", 12, 240, BRAK, "Asia/Dubai", "GST-4")                                                         \
    X("karaczi", "Karaczi", 30, 300, BRAK, "Asia/Karachi", "PKT-5")                                                   \
    X("delhi", "Nowe Delhi", 13, 330, BRAK, "Asia/Kolkata", "IST-5:30")                                               \
    X("dhaka", "Dhaka", 31, 360, BRAK, "Asia/Dhaka", "BST-6")                                                         \
    X("bangkok", "Bangkok", 14, 420, BRAK, "Asia/Bangkok", "ICT-7")                                                   \
    X("pekin", "Pekin", 15, 480, BRAK, "Asia/Shanghai", "CST-8")                                                      \
    X("tokio", "Tokio", 16, 540, BRAK, "Asia/Tokyo", "JST-9")                                                         \
    X("adelaide", "Adelaide", 32, 570, AUSTRALIA, "Australia/Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3")             \
    X("sydney", "Sydney", 17, 600, AUSTRALIA, "Australia/Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3")                     \
    X("brisbane", "Brisbane", 33, 600, BRAK, "Australia/Brisbane", "AEST-10")                                         \
    X("auckland", "Auckland", 18, 720, NZ, "Pacific/Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3")
#define C1_STREFY_CZASU_MAKS 33
/* Inline so protocol validators linked without c1_czas.c (nadzorca, skarbiec, fuzzers) can check C1_UST_STREFA_CZASU. */
static inline int c1_strefa_czasu_jest(int nr)
{
    return nr >= 0 && nr <= C1_STREFY_CZASU_MAKS;
}

struct c1_miasto {
    const char *klucz, *nazwa;
    int nr;
    int odstep; /* minutes east of UTC, without summer time */
    enum c1_letni letni;
    const char *iana, *posix;
};
extern const struct c1_miasto c1_miasta[];
extern const int c1_miasta_n;
/* Active system time zone for this process (default 0 = Warsaw; invalid nr falls back to 0). */
void c1_strefa_czasu_ustaw(int nr);
int c1_strefa_czasu(void);
int c1_strefa_czasu_indeks(int nr);
const struct c1_miasto *c1_strefa_czasu_opis(void);
/* Local time in the active zone at utc; returns its offset from UTC in minutes (summer time included). */
int c1_czas_lokalny(int64_t utc, struct c1_data *d);
/* Inverse of c1_czas_lokalny for local FAT/exFAT timestamps on USB sticks. */
int64_t c1_czas_na_utc(int64_t lokalny);
/* Local time in city m (0..c1_miasta_n - 1) at utc; returns its offset from UTC in minutes (summer time included). */
int c1_czas_miasta(int m, int64_t utc, struct c1_data *d);
/* The city with key k (n bytes, not NUL-terminated), or -1. */
int c1_miasto_klucz(const char *k, size_t n);
/* "UTC", "UTC+1", "UTC−3", "UTC+5:30" (Unicode minus U+2212). */
void c1_strefa_utc_tekst(int odstep, char *buf, size_t n);
/* Season-independent offset label for dropdowns: "" for UTC, "UTC+1 / +2" for DST zones, else c1_strefa_utc_tekst. */
void c1_strefa_zakres_tekst(int m, char *buf, size_t n);
const char *c1_dzien_tygodnia(int dt);   /* "poniedziałek" */
const char *c1_dzien_skrot(int dt);      /* "pon." */
const char *c1_miesiac_dopelniacz(int m); /* "listopada" */
const char *c1_miesiac_skrot(int m);     /* "lis" */
/* The names are Polish texts in tables: shown with c1_t(…) (c1_jezyk.h). A file's date: przybornik/c1_data.h. */

#endif
