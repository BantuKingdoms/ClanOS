#!/bin/sh
# Buduje same warstwy aplikacji ze Sklepu (0.25.0, ADR 0094) — bez jądra, rdzenia i obrazów startowych. Używa go workflow
# .github/workflows/sklep.yml (wydanie c1-sklep: aplikacje mają własne wersje, niezależne od wydań C1), człowiek może też.
# Warstwę składa ten sam scripts/zbuduj-strefe.sh co budowa C1, razem z obrazem bazowym (warstwa leży na nim i nie może
# mieć jego plików), więc potrzebuje tego samego: nagłówków UAPI jądra (scripts/zbuduj-jadro.sh --naglowki), musl,
# programów strefy, Mesy, FFmpeg i sterownika VA strefy.
# Wynik: build/wynik/c1-sklep-<obraz>.img i .img.linia każdej aplikacji (scripts/aplikacje-sklepu.py; z osobną wersją
# angielską też c1-sklep-<obraz>-en.img — ADR 0103) oraz
# build/wynik/strefa-baza.zgodnosc (ADR 0073: dla jakiego obrazu bazowego są te warstwy).
. "$(dirname "$0")/wspolne.sh"

[ -d "$C1_NAGLOWKI/include/linux" ] || "$C1_REPO/scripts/zbuduj-jadro.sh" --naglowki
"$C1_REPO/scripts/zbuduj-musl.sh"
info "programy strefy (musl, statycznie)"
make -s -C "$C1_REPO" BUDOWA="$C1_BUDOWA" NAGLOWKI="$C1_NAGLOWKI/include" programy-strefy
"$C1_REPO/scripts/zbuduj-mese.sh"
"$C1_REPO/scripts/zbuduj-ffmpeg.sh"
"$C1_REPO/scripts/zbuduj-strefe.sh"
python3 -I "$C1_REPO/scripts/zgodnosc-bazy.py" > "$C1_WYNIK/strefa-baza.zgodnosc" || blad "zgodność obrazu bazowego"
for o in $(python3 -I "$C1_REPO/scripts/aplikacje-sklepu.py" --warstwy); do
    [ -s "$C1_WYNIK/c1-sklep-$o.img.linia" ] || blad "brak warstwy aplikacji $o"
done
info "gotowe: warstwy aplikacji ze Sklepu dla obrazu bazowego $(cut -c1-16 "$C1_WYNIK/strefa-baza.zgodnosc")…"
