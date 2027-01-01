#!/bin/sh
# Stanowisko na hoście (0.10.1 krok 5; tak krok 1 znalazł regułę 28): kompozytor strefy zbudowany na tym komputerze
# z ASan/UBSan i prawdziwy Firefox z obrazu strefy (build/strefa-przegladarka) w chroot — bez maszyny wirtualnej, w kilka
# minut. Wejście kompozytora to kolejka FIFO jako /dev/input/event0 (jak virtio-input z VMM), ekran w pamięci
# (testy/stanowisko/ekran.c). Firefox loguje protokół Wayland (WAYLAND_DEBUG) — widać, co dostaje i co wysyła.
# Użycie: scripts/stanowisko.sh [scenariusz] — domyślnie testy/stanowisko/palce.py (przewijanie dwoma palcami po nowej
# karcie, plan 0.10.1 krok 5); C1_EKRAN=SZERxWYS — inny rozmiar ekranu sesji (0.11.4, np. 1366x640 jak okno sesji
# na laptopie); C1_EKRAN_POTEM=SZERxWYS@S — po S sekundach ekran sesji zmienia rozmiar (jak C1 maksymalizujący okno sesji
# zaraz po starcie jej programu; 2026-12-03, testy/stanowisko/ekran.c; od 0.18.0 lista „SZERxWYS@S,…”, S także w ms
# „@2500ms”; scenariusz rozmiar.py — wiele zmian rozmiaru pod rząd, lista domyślna niżej); C1_SKALA=150 — Firefox w skali
# interfejsu C1 (0.21.0 krok 7: layout.css.devPixelsPerPx jak w gosc; scenariusz skala.py);
# C1_JEZYK=en i C1_MOTYW=ciemny — język i motyw C1 jak w gosc (0.28.0, ADR 0103; scenariusz motyw.py). Wynik: build/stanowisko/{firefox,kompozytor}.log, zrzuty *.ppm. Wymaga: root (unshare -m,
# chroot), scripts/zbuduj.sh (obraz strefy). Narzędzie do szukania błędów — nie wchodzi do scripts/testy.sh (Firefox
# na hoście zależy od komputera budowy; od 0.10.1 przeglądarkę sprawdza tylko właściciel na sprzęcie — AGENTS.md).
. "$(dirname "$0")/wspolne.sh"
SCEN=${1:-$C1_REPO/testy/stanowisko/palce.py}
WYNIK=${C1_STANOWISKO_WYNIK:-$C1_BUDOWA/stanowisko} # 0.28.5: osobny folder — dwa programy naraz
# 0.14.0 step 3 (T8): C1_ELECTRON=<rozpakowany Electron z wydania na GitHubie> — Electron (silnik Discorda) zamiast
# Firefoksa, na obrazie bazowym z warstwą Discorda (build/strefa-discord); scenariusz testy/stanowisko/electron.py
OBRAZ=$C1_BUDOWA/strefa-przegladarka
[ -z "${C1_ELECTRON:-}${C1_DISCORD:-}" ] || OBRAZ=$C1_BUDOWA/strefa-discord
# 0.32.6 (ADR 0132): C1_SPOTIFY=<folder usr/share/spotify z paczki .deb> — Spotify na swojej warstwie (build/strefa-spotify);
# scenariusz testy/stanowisko/spotify.py. Dla obu paczek producentów: C1_PACZKA_ENV="NAZWA=wartość NAZWA=" — zmienna dodana
# albo zabrana, C1_PACZKA_ARGS — argumenty zamiast „--disable-gpu --no-sandbox”, C1_STRACE="strace -f -o PLIK" — program pod
# strace; C1_NA_START — ile sekund do początku scenariusza (25)
[ -z "${C1_SPOTIFY:-}" ] || { OBRAZ=$C1_BUDOWA/strefa-spotify; export C1_WARSTWA_PRZEGLADARKI="$C1_BUDOWA/strefa-obraz-przegladarka"; }
# 0.28.5: C1_LIBREOFFICE=1 — LibreOffice z jego warstwy (build/strefa-libreoffice); scenariusz testy/stanowisko/libreoffice.py
[ -z "${C1_LIBREOFFICE:-}" ] || OBRAZ=$C1_BUDOWA/strefa-libreoffice
[ -x "$OBRAZ/usr/bin/firefox-esr" ] || [ -n "${C1_ELECTRON:-}${C1_DISCORD:-}${C1_SPOTIFY:-}${C1_LIBREOFFICE:-}" ] || { echo "[c1] brak obrazu strefy: najpierw scripts/zbuduj.sh"; exit 1; }
[ -d "$OBRAZ/usr/lib/c1" ] || { echo "[c1] brak obrazu strefy: najpierw scripts/zbuduj.sh"; exit 1; }
rm -rf "$WYNIK"; mkdir -p "$WYNIK"
# 0.18.0: rozmiar.py — the frame dragged smaller and back (8 px every 200 ms), then maximise / restore fast (120 ms)
if [ "$(basename "$SCEN")" = rozmiar.py ] && [ -z "${C1_EKRAN_POTEM:-}" ]; then
    C1_EKRAN_POTEM=$(awk 'BEGIN { t = 32000; s = "";
        for (i = 1; i <= 45; i++) { s = s sprintf("%dx%d@%dms,", 1024 - 8 * i, 700 - 5 * i, t); t += 200 }
        for (i = 44; i >= 0; i--) { s = s sprintf("%dx%d@%dms,", 1024 - 8 * i, 700 - 5 * i, t); t += 200 }
        for (i = 0; i < 20; i++) { s = s sprintf("%s@%dms,", i % 2 ? "1024x700" : "700x500", t); t += 120 }
        printf "%s900x640@%dms", s, t + 1000 }')
    export C1_EKRAN_POTEM
fi
# 0.24.0 (#67): film_rozmiar.py — once the film plays (30 s): dragged smaller and back every 150 ms, then 40 fast swaps
if [ "$(basename "$SCEN")" = film_rozmiar.py ] && [ -z "${C1_EKRAN_POTEM:-}" ]; then
    C1_EKRAN_POTEM=$(awk 'BEGIN { t = 30000; s = "";
        for (i = 1; i <= 45; i++) { s = s sprintf("%dx%d@%dms,", 1024 - 8 * i, 700 - 5 * i, t); t += 150 }
        for (i = 44; i >= 0; i--) { s = s sprintf("%dx%d@%dms,", 1024 - 8 * i, 700 - 5 * i, t); t += 150 }
        for (i = 0; i < 40; i++) { s = s sprintf("%s@%dms,", i % 2 ? "1024x700" : "640x420", t); t += 80 }
        printf "%s900x640@%dms", s, t + 1000 }')
    export C1_EKRAN_POTEM
fi
gcc -std=c11 -g -O1 -D_GNU_SOURCE -fsanitize=address,undefined -fno-omit-frame-pointer \
    -I"$C1_REPO/src/strefa/kompozytor" -I"$C1_REPO/src/strefa/gosc" -I"$C1_REPO/src/ekran" -I"$C1_REPO/src/wspolne" -I"$C1_BUDOWA/naglowki/include" \
    $(ls "$C1_REPO"/src/strefa/kompozytor/*.c | grep -v '/drm\.c$') "$C1_REPO/src/ekran/odczyt.c" "$C1_REPO/src/wspolne/c1_pomiar.c" "$C1_REPO/src/wspolne/c1_schowek.c" "$C1_REPO/testy/stanowisko/ekran.c" \
    -o "$WYNIK/kompozytor"
gcc -std=c11 -O1 -Wall -Wextra -o "$WYNIK/patrz" "$C1_REPO/testy/stanowisko/patrz.c" # 0.11.0: inotify for pobrane.py
echo "[c1] stanowisko: kompozytor strefy na hoście + Firefox z obrazu strefy ($(basename "$SCEN"))"
r=0
C1_ELECTRON="${C1_ELECTRON:-}" C1_DISCORD="${C1_DISCORD:-}" C1_SPOTIFY="${C1_SPOTIFY:-}" C1_LIBREOFFICE="${C1_LIBREOFFICE:-}" C1_PROXY="${C1_PROXY:-}" C1_CA="${C1_CA:-}" C1_KOMPOZYTOR="$WYNIK/kompozytor" C1_AGENT="$C1_BUDOWA/bin/agent" PATRZ="$WYNIK/patrz" timeout --kill-after=10 "${C1_STANOWISKO_CZAS:-600}" unshare -m --propagation private \
    python3 -I "$C1_REPO/testy/stanowisko/stanowisko.py" "$OBRAZ" "$WYNIK" "$SCEN" || r=1
if [ $r -eq 0 ]; then info "stanowisko: wszystko zaliczone"; else echo "[c1] stanowisko: BŁĄD (logi: $WYNIK)"; fi
exit $r
