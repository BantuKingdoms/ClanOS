#!/bin/sh
# Pliki wydania na GitHubie (0.22.0 krok 6, ADR 0090) — jedna lista dla .github/workflows/c1.yml:
#
#   scripts/pliki-wydania.sh glowna|beta WERSJA [KATALOG]    → ścieżki plików wydania c1-v<WERSJA>, po jednej w wierszu
#   scripts/pliki-wydania.sh --galaz-beta [KATALOG]          → pliki stałego wydania c1-galaz-beta (ogłoszenie)
#
# KATALOG — wynik budowy (domyślnie build/wynik). Wydanie Główne: obrazy (ISO, USB) z sumami, paczka aktualizacji,
# ogłoszenia (c1-ogloszenie.bin formatu 1 dla C1 do 0.12.x i c1-ogloszenie2.bin), SHA256SUMS. Wydanie Beta — to samo
# bez formatu 1 (C1 do 0.12.x nie zna gałęzi; zbuduj-usb.sh go nie robi). Ogłoszenie Bety idzie też do c1-galaz-beta —
# stąd czyta je C1 na Becie (ADR 0090 pkt 7); budowa z main nigdy tam nie pisze. Test: testy/host/test_wydania.sh.
# Od 0.25.0 (ADR 0094) wydanie C1 nie ma katalogu Sklepu ani obrazów aplikacji — mają własne wersje w wydaniu c1-sklep
# (.github/workflows/sklep.yml). Wyjątek: katalog formatu 1 (c1-sklep.bin) dla C1 do 0.24.x, który czyta go z najnowszego
# wydania Głównego — zamrożony jak ogłoszenie formatu 1: c1.yml przenosi go z poprzedniego wydania (jest na liście, gdy
# leży w KATALOGU), „Daily announcement” podpisuje go co dzień od nowa.
set -eu
if [ "${1:-}" = --galaz-beta ]; then
    printf '%s\n' "${2:-build/wynik}/c1-ogloszenie2.bin"
    exit 0
fi
case ${1:-} in glowna | beta) ;; *) echo "użycie: pliki-wydania.sh glowna|beta WERSJA [KATALOG] | --galaz-beta [KATALOG]" >&2; exit 2 ;; esac
G=$1 W=${2:?WERSJA} K=${3:-build/wynik}
printf '%s\n' "$W" | grep -Eqx '[0-9]+\.[0-9]+\.[0-9]+' || { echo "pliki-wydania: wersja jak 0.22.3, nie „$W”" >&2; exit 2; }
printf '%s\n' "$K/c1-$W.iso" "$K/c1-$W.iso.sha256" "$K/c1-$W-usb.img.xz" "$K/c1-$W-usb.img.xz.sha256" "$K/c1-$W.c1a"
[ "$G" = beta ] || printf '%s\n' "$K/c1-ogloszenie.bin"
printf '%s\n' "$K/c1-ogloszenie2.bin"
[ "$G" = beta ] || [ ! -f "$K/c1-sklep.bin" ] || printf '%s\n' "$K/c1-sklep.bin"
printf '%s\n' "$K/SHA256SUMS"
