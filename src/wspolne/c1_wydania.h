/* C1 — where C1's releases are: the one place of the repository's address in the code (0.19.0, ADR 0085). The download
 * zone (src/strefa/gosc/pobieranie.c) asks the sources in this order for every file — the announcement, a package, the
 * Sklep's catalog, an application's image — and takes the first one that has it: a source without the file (an HTTP
 * error: curl's code 22, nothing written) passes the question on to the next; once one has a file, the ones after it
 * are not asked. What C1 trusts is never the source but the signature of the release key — the writing program checks
 * it, the freshness and the version (ADR 0046, 0056).
 * 0.19.0 was the bridge; from 0.19.1 C1 is released only from ClanOS, and from 0.20.0 (ADR 0087) C1 asks
 * nothing of the old repository (Clan-OS): one source. The loop over the sources stays (a second one is one line).
 * The test of updates and of the Sklep: one pretend repository on the test server (scripts/test-aktualizacja-siec.sh,
 * test-sklep.sh) — every question outside it fails the test. Every address ends with '/'; what follows is "latest/download/<file>" or "download/c1-v<w>/<file>". */
#ifndef C1_WYDANIA_H
#define C1_WYDANIA_H

#define C1_WYDANIA(X)                                                                                                 \
    X("https://github.com/BantuKingdoms/ClanOS/releases/") /* the repository of C1 (from 0.19.1) */
#define C1_WYDANIA_TESTU(X) X("https://10.0.2.2:8443/c1/") /* as many pretend repositories as C1 has sources */
#define C1_WYDANIA_ADRES_MAKS 64 /* the longest address above, with room */
/* 0.22.0 step 4 (ADR 0090 pkt 7, 8): where the announcement and the Sklep's catalog of an update branch are — the Main
 * branch: the newest release ("latest", never a prerelease); the Beta branch: the one prerelease that keeps its name,
 * c1-galaz-beta (letters, digits and '-': linia_cel_dobry). `plik` a string literal. */
#define C1_GALAZ_GLOWNA 0
#define C1_GALAZ_BETA 1
#ifndef C1_GALAZ_BUDOWY /* the branch this C1 was built for (Makefile, from C1_GALAZ — ADR 0090 pkt 6) */
#define C1_GALAZ_BUDOWY C1_GALAZ_GLOWNA
#endif
#if C1_GALAZ_BUDOWY == C1_GALAZ_BETA
#define C1_WERSJA_BETA_DOP " BETA"
#else
#define C1_WERSJA_BETA_DOP ""
#endif
#define C1_WERSJA_PELNA C1_WERSJA C1_WERSJA_BETA_DOP /* 0.22.0 step 5 (ADR 0090 pkt 1): "0.22.3 BETA" on Beta builds */
#define C1_GALAZ_BETA_WYDANIE "c1-galaz-beta"
#define C1_GALAZ_CEL(beta, plik) ((beta) ? "download/" C1_GALAZ_BETA_WYDANIE "/" plik : "latest/download/" plik)

#endif
