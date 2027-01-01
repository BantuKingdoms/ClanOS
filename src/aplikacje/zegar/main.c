/* C1 Zegar — native application: an analog dial and the time and date in the active time zone (ADR 0008); under it
 * (0.20.5) the second clock — the time in a city the user chooses, information only (drugi.c).
 * Sandbox: UID 200, seccomp (base + memfd_create, ftruncate), Landlock without any path; its channel to skarbiec
 * (fd 4) keeps only the city of the second clock. Documentation: docs/komponenty/aplikacje.md. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "c1_czas.h"
#include "c1_jezyk.h"
#include "c1_uslugi.h"
#include "zegar.h"

struct c1_apl apl;
static time_t ostatnia;

static void wskazowka(struct c1_obraz *o, float cx, float cy, float kat, float dl, float ogon, float g, uint32_t kolor)
{
    float s = sinf(kat), c = cosf(kat);
    c1_kreska(o, cx - s * ogon, cy + c * ogon, cx + s * dl, cy - c * dl, g, kolor);
}

static void rysuj(struct c1_obraz *o, const struct c1_motyw *m)
{
    struct timespec t;
    struct c1_data d;
    const struct c1_miasto *st = c1_strefa_czasu_opis();
    char buf[64], utc_t[16], strefa[96];
    const float cx = 140, cy = 44 + 128, r = 92, pi = 3.14159265f;
    int i, odstep;
    int32_t x = 272;

    clock_gettime(CLOCK_REALTIME, &t);
    odstep = c1_czas_lokalny((int64_t)t.tv_sec, &d);
    /* dial: the one rich element of the window */
    c1_kolo(o, cx, cy, r, c1_kolor(m->pole, 255));
    c1_okrag(o, cx, cy, r, 1.0f, c1_kolor(m->tekst, 30));
    for (i = 0; i < 60; i++) {
        float a = (float)i * pi / 30.0f, dl = i % 15 == 0 ? 12.0f : (i % 5 == 0 ? 8.0f : 3.0f);
        float g = i % 5 == 0 ? 2.0f : 1.0f;
        c1_kreska(o, cx + sinf(a) * (r - 8 - dl), cy - cosf(a) * (r - 8 - dl), cx + sinf(a) * (r - 8),
                  cy - cosf(a) * (r - 8), g, c1_kolor(i % 5 == 0 ? m->tekst2 : m->tekst3, 255));
    }
    wskazowka(o, cx, cy, ((float)(d.godzina % 12) + (float)d.minuta / 60.0f) * pi / 6.0f, 46, 8, 5, c1_kolor(m->tekst, 255));
    wskazowka(o, cx, cy, ((float)d.minuta + (float)d.sekunda / 60.0f) * pi / 30.0f, 70, 10, 3.5f, c1_kolor(m->tekst, 255));
    wskazowka(o, cx, cy, (float)d.sekunda * pi / 30.0f, 78, 16, 1.5f, c1_kolor(m->akcent, 255));
    c1_kolo(o, cx, cy, 4.5f, c1_kolor(m->akcent, 255));

    snprintf(buf, sizeof buf, "%d:%02d", d.godzina, d.minuta);
    x += c1_tekst(o, C1_CZ_ZEGAR, x, 44 + 118, buf, c1_kolor(m->tekst, 255), 0);
    snprintf(buf, sizeof buf, ":%02d", d.sekunda);
    c1_tekst(o, C1_CZ_TYTUL, x + 4, 44 + 118, buf, c1_kolor(m->tekst3, 255), 0);
    snprintf(buf, sizeof buf, "%s, %d %s %d", c1_t(c1_dzien_tygodnia(d.dzien_tygodnia)), d.dzien, c1_t(c1_miesiac_dopelniacz(d.miesiac)),
             d.rok);
    c1_tekst(o, C1_CZ_TEKST, 274, 44 + 156, buf, c1_kolor(m->tekst2, 255), 0);
    c1_strefa_utc_tekst(odstep, utc_t, sizeof utc_t);
    if (st->letni != C1_LETNI_BRAK)
        snprintf(strefa, sizeof strefa, d.letni ? T("%s, czas letni (%s)") : T("%s, czas zimowy (%s)"), c1_t(st->nazwa), utc_t);
    else if (strcmp(st->klucz, "utc") == 0)
        snprintf(strefa, sizeof strefa, "%s", c1_t(st->nazwa));
    else
        snprintf(strefa, sizeof strefa, "%s (%s)", c1_t(st->nazwa), utc_t);
    c1_tekst(o, C1_CZ_MALA, 274, 44 + 180, strefa, c1_kolor(m->tekst3, 255), apl.szer - 274 - 20);
    drugi_rysuj(o, m, (int64_t)t.tv_sec);
}

static void wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    if (drugi_wskaznik(rodzaj, x, y, przycisk))
        c1_apl_odswiez(&apl);
}

static void klawisz(unsigned kod, int wartosc, unsigned mody)
{
    (void)mody;
    if (drugi_klawisz(kod, wartosc))
        c1_apl_odswiez(&apl);
}

static void przewin(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    (void)dx;
    if (drugi_przewin(x, y, dy))
        c1_apl_odswiez(&apl);
}

/* Every second a new picture; a choice of the second clock is saved a moment after the last change. */
static int zegar(void)
{
    struct timespec t;
    int zapis = drugi_zegar(), ms;
    clock_gettime(CLOCK_REALTIME, &t);
    if (t.tv_sec != ostatnia) {
        ostatnia = t.tv_sec;
        c1_apl_odswiez(&apl);
    }
    ms = (int)(1000 - t.tv_nsec / 1000000) + 2;
    return zapis >= 0 && zapis < ms ? zapis : ms;
}

int main(void)
{
    apl.tag = TAG;
    apl.numer = C1_APL_ZEGAR;
    apl.szer = 540;
    apl.wys = 396; /* 0.20.5: 316 + the second clock */
    apl.rysuj = rysuj;
    apl.wskaznik = wskaznik;
    apl.klawisz = klawisz;
    apl.przewin = przewin;
    apl.zegar = zegar;
    apl.zamykanie = drugi_zapisz;
    drugi_wczytaj();
    apl.kanaly[0].fd = FD_SKARBIEC;
    apl.kanaly[0].dane = drugi_skarb;
    c1_apl_uruchom(&apl);
}
