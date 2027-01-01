#!/bin/sh
# Sprawdza powtarzalność builda: buduje wszystko drugi raz w osobnym katalogu (z tym samym
# SOURCE_DATE_EPOCH) i porównuje sumy SHA-256 wyników. Trwa tyle co pełny build (~3–8 min).
# Gałąź budowy (0.22.0, ADR 0090) — z C1_GALAZ, jak pierwszy build: sprawdź każdą gałąź osobno
# (C1_GALAZ=beta scripts/zbuduj.sh && C1_GALAZ=beta scripts/sprawdz-powtarzalnosc.sh).
. "$(dirname "$0")/wspolne.sh"
DRUGI=${1:-$C1_BUDOWA/powtorka}
[ -f "$C1_WYNIK/SHA256SUMS" ] || blad "najpierw scripts/zbuduj.sh"
mkdir -p "$DRUGI/pobrane"
cp "$C1_BUDOWA"/pobrane/linux-"$C1_JADRO_WERSJA".tar.* "$DRUGI/pobrane/" 2>/dev/null || true
cp -r "$C1_BUDOWA/pobrane/efi" "$C1_BUDOWA/pobrane/pliki-kart" "$C1_BUDOWA/pobrane/mikrokod" "$DRUGI/pobrane/" 2>/dev/null || true
C1_BUDOWA=$DRUGI "$C1_REPO/scripts/zbuduj.sh" > "$DRUGI.log" 2>&1 || blad "drugi build nie powiódł się ($DRUGI.log)"
obrazy() { (cd "$1" && sha256sum "c1-$C1_WERSJA.iso" "c1-$C1_WERSJA-usb.img"); }
obrazy "$C1_WYNIK" > "$DRUGI.obrazy1"; obrazy "$DRUGI/wynik" > "$DRUGI.obrazy2"
if diff "$C1_WYNIK/SHA256SUMS" "$DRUGI/wynik/SHA256SUMS" && diff "$DRUGI.obrazy1" "$DRUGI.obrazy2"; then
    info "powtarzalny: oba buildy dały identyczne pliki (także całe ISO i obraz USB)"
else
    blad "wyniki różnią się (powyżej)"
fi
