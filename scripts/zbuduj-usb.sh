#!/bin/sh
# Składa obraz C1 na pendrive z miejscem na dane (ADR 0016; A/B od 0.7.0, ADR 0022):
#   build/wynik/c1-<wersja>-usb.img (+ .img.xz do pobrania; z --test: c1-<wersja>-test-usb.img z c1-test.efi — testy)
# GPT:  1. „C1-EFI”  (FAT32, 1600 MiB — do 0.10.9 krok 4 280 MiB; format 2 — src/wspolne/c1_uklad.h): shim + GRUB (z Ubuntu),
#          MokManager, grub.cfg, grubenv, dwa miejsca na system: /c1/a.img (c1.efi tej wersji i za nim obraz strefy
#          przeglądarki z drzewem dm-verity — 0.10.9 krok 4, ADR 0050) i /c1/b.img, po 768 MiB (do kroku 4b po 128 MiB)
#       2. „C1-DANE” (64 MiB, same zera): zaszyfrowany magazyn tworzy skarbiec przy pierwszym starcie; wcześniej
#          nadzorca powiększa pustą C1-DANE do końca pendrive'a (0.8.0, ADR 0033, src/nadzorca/powieksz.c).
# Instalacja kopiuje C1-EFI na dysk (bez miejsca B); aktualizacja zapisuje nieużywane miejsce (A/B) i — gdy się
# zmieniły — pliki startowe obok starych (0.9.0, ADR 0038). W miejscu A: manifest systemu i manifest plików startowych.
# Aktualizacje przez sieć (0.10.5 krok 2, ADR 0046): z gotowej C1-EFI także paczka aktualizacji
# (build/wynik/c1-<wersja>.c1a: miejsce A i pliki startowe) i jej ogłoszenie (build/wynik/c1-ogloszenie.bin: wersja,
# skrót paczki, opisy wersji z CHANGELOG.md — scripts/opisy-wersji.py), podpisane tym samym kluczem co manifesty.
# Od 0.13.0 (ADR 0056) dwa ogłoszenia: c1-ogloszenie.bin (format 1 — dla C1 do 0.12.x, nigdy się nie zmienia)
# i c1-ogloszenie2.bin (format 2 z czasem podpisu — czyta je C1 od 0.13; workflow „Daily announcement” podpisuje je co dzień
# od nowa, więc nie ma go w SHA256SUMS: chroni je własny podpis).
# Wymaga: scripts/zbuduj.sh (jądro, programy, obrazy, c1.efi).
. "$(dirname "$0")/wspolne.sh"

# 0.13.0 step 4 (ADR 0059): --test — the same stick with c1-test.efi (the log on the serial port) for the tests in QEMU,
# c1-<version>-test-usb.img; no package, announcements or .xz (never released)
USB=$C1_BUDOWA/usb EFI=$C1_WYNIK/c1.efi WYJSCIE=$C1_WYNIK/c1-$C1_WERSJA-usb.img TEST=
if [ "${1:-}" = --test ]; then USB=$C1_BUDOWA/usb-test EFI=$C1_WYNIK/c1-test.efi WYJSCIE=$C1_WYNIK/c1-$C1_WERSJA-test-usb.img TEST=1; fi
# 0.10.9 step 4b (ADR 0050, the owner's D10 "A": more room, with a reserve): slots of 768 MiB (128 MiB before), the
# C1-EFI 1600 MiB = two slots + 64 MiB for the boot files (an update writes the new ones beside the old ones)
SLOT_MIB=768
ESP_MIB=1600
DANE_MIB=64
PODPISZ=$C1_BUDOWA/obj/podpisz
WYDANIE=$C1_BUDOWA/obj/wydanie
[ -f "$EFI" ] && [ -f "$C1_WYNIK/wydanie" ] && [ -f "$C1_BUDOWA/gen/start/tryby.txt" ] && [ -x "$PODPISZ" ] && [ -x "$WYDANIE" ] \
    || blad "najpierw zbuduj system: scripts/zbuduj.sh"
for n in apt-get dpkg-deb mformat mmd mcopy mshowfat sfdisk xz truncate od; do command -v $n >/dev/null || blad "brak $n (scripts/przygotuj-srodowisko.sh)"; done

info "obraz USB $WYJSCIE"
rm -rf "$USB"; mkdir -p "$USB"

# Slot A: an inner FAT with /c1.efi (GRUB opens it with loopback), right after it sterowniki.img (0.33.0, ADR 0134)
# and the zone images with their dm-verity trees (ADR 0050, 0066), ending at the slot manifest's fat_bajty.
[ -f "$C1_WYNIK/sterowniki.img" ] || blad "brak obrazu sterowników $C1_WYNIK/sterowniki.img (scripts/zbuduj-obraz.sh)"
STREFA="$C1_WYNIK/sterowniki.img"
for n in $C1_OBRAZY_STREF; do
    [ -f "$C1_WYNIK/strefa-$n.img" ] || blad "brak obrazu strefy $C1_WYNIK/strefa-$n.img (scripts/zbuduj-strefe.sh)"
    STREFA="$STREFA $C1_WYNIK/strefa-$n.img"
done
EFI_MIB=$(( ($(stat -c %s "$EFI") + 2 * 1048576 - 1) / 1048576 ))
obraz_fat "$USB/slot-a.fat" "$EFI_MIB" 4b315341 "$EFI:/c1.efi"
# shellcheck disable=SC2086 # the images, in their order
cat "$USB/slot-a.fat" $STREFA > "$USB/a.img"
SLOT_BAJTY=$(stat -c %s "$USB/a.img")
MIEJSCE=$(( (SLOT_MIB - 1) * 1048576 )) # up to the manifests in the slot's last MiB
[ "$SLOT_BAJTY" -le "$MIEJSCE" ] ||
    blad "c1.efi, sterowniki i obrazy stref nie mieszczą się w miejscu A/B: brakuje $(( (SLOT_BAJTY - MIEJSCE + 1023) / 1024 )) KiB"
STER_MIB=$(( ($(stat -c %s "$C1_WYNIK/sterowniki.img") + 524288) >> 20 ))
info "miejsce A ($SLOT_MIB MiB): c1.efi $((EFI_MIB)) MiB + sterowniki $((STER_MIB)) MiB + obrazy stref $(( (SLOT_BAJTY >> 20) - EFI_MIB - STER_MIB )) MiB, zapas $(( (MIEJSCE - SLOT_BAJTY) >> 20 )) MiB"
truncate -s ${SLOT_MIB}M "$USB/a.img"
"$PODPISZ" slot "$USB/a.img" "$C1_WERSJA" "$(cat "$C1_WYNIK/wydanie")" "$SLOT_BAJTY" || blad "manifest slotu A"
truncate -s ${SLOT_MIB}M "$USB/b.img" # slot B: empty until the first update
"$PODPISZ" grubenv "$USB/grubenv" || blad "grubenv"

{ grub_poczatek; cat <<CFG; } > "$USB/grub.cfg"
# A/B (0.7.0, ADR 0022): system jest w /c1/a.img albo /c1/b.img (w środku jeden plik: c1.efi — jądro z rdzeniem,
# podpisane kluczem C1). grubenv: c1_slot = potwierdzone miejsce; c1_nowy = do wypróbowania raz (po aktualizacji);
# c1_start = co uruchomiono teraz; c1_proba = ostatnia próba, dopóki C1 jej nie potwierdzi albo nie zgłosi.
# Tryb ratunkowy (0.13.0 krok 3, ADR 0058): Esc w ciągu 1 s albo dwa starty potwierdzonego miejsca bez pulpitu
# (c1_licznik: 1, 2 — C1 zeruje go, gdy pokaże pulpit) → menu: C1, tryb ratunkowy (c1_tryb=r — ten sam c1.efi, nadzorca
# uruchamia tylko ekran ratunkowy), poprzednia wersja (drugie miejsce jako próba). Menu na konsoli firmware (ASCII).
# Everything from the partition GRUB itself was loaded from — with C1 on the disk and a C1 stick
# plugged in, its search by /.disk/info may find the other one first.
regexp --set=1:c1_dysk '^\(([^)]+)\)' "\$cmdpath"
if [ -n "\$c1_dysk" -a -e "(\$c1_dysk)/c1/a.img" ]; then set root=\$c1_dysk; fi
c1_obraz_startowy
echo ""
load_env --file /boot/grub/grubenv c1_slot c1_nowy c1_proba c1_licznik c1_jezyk
$(! klucz_do_wpisania "$TEST" || grub_klucz)
if [ "\$c1_slot" != b ]; then set c1_slot=a; fi
if [ "\$c1_slot" = a ]; then set c1_inne=b; else set c1_inne=a; fi
export root c1_slot c1_nowy c1_proba c1_licznik c1_inne

# Here only when the system could not be loaded: damaged (a computer that does not know C1's key stops earlier — ADR
# 0108 — except a developer build, whose key is not offered). Both languages, in ASCII (ADR 0100).
function c1_nie_moze {
    terminal_output console
    set color_normal=white/black
    echo "Clan C1 $C1_WERSJA nie moze wystartowac."
    echo "System na tym nosniku jest uszkodzony albo Secure Boot nie zna klucza C1."
    echo "Wlacz komputer z pendrive'a C1: Instalator naprawi system (dane zostana)."
    echo "Albo wylacz Secure Boot w BIOS-ie."
    echo ""
    echo "Clan C1 $C1_WERSJA cannot start."
    echo "The system on this disk or stick is damaged, or Secure Boot does not know C1's key."
    echo "Start the computer from a C1 stick: the Installer repairs the system (your data stay)."
    echo "Or turn off Secure Boot in the BIOS."
    sleep 600
}

# \$1 = "r": the rescue mode (the confirmed slot; a waiting try stays waiting).
function c1_uruchom {
    set c1_tryb=\$1
    set c1_start=\$c1_slot
    if [ "\$c1_tryb" != r ]; then
        if [ "\$c1_nowy" = a -o "\$c1_nowy" = b ]; then
            set c1_start=\$c1_nowy
            set c1_proba=\$c1_nowy
        fi
        set c1_nowy=
    fi
    if [ "\$c1_start" = "\$c1_slot" -a "\$c1_tryb" != r ]; then
        if [ "\$c1_licznik" = 1 -o "\$c1_licznik" = 2 ]; then set c1_licznik=2; else set c1_licznik=1; fi
    fi
    save_env --file /boot/grub/grubenv c1_start c1_nowy c1_proba c1_licznik c1_tryb
    loopback c1sys /c1/\${c1_start}.img
    linux (c1sys)/c1.efi
    boot
    # A new slot that does not load: straight back to the confirmed one (C1 tells the owner after the start).
    if [ "\$c1_start" != "\$c1_slot" ]; then
        loopback -d c1sys
        set c1_start=\$c1_slot
        save_env --file /boot/grub/grubenv c1_start
        loopback c1sys /c1/\${c1_start}.img
        linux (c1sys)/c1.efi
        boot
    fi
    c1_nie_moze
}

# No Esc and no two failed starts: straight on, with the boot screen and no menu.
if [ "\$c1_licznik" != 2 ]; then
    if sleep --interruptible 1; then c1_uruchom; fi
fi
terminal_output console
set color_normal=white/black
set menu_color_normal=white/black
set menu_color_highlight=black/white
if [ "\$c1_licznik" = 2 ]; then
    set default=1
    set timeout=10
else
    set default=0
    set timeout=-1
fi
set timeout_style=menu
menuentry "Clan C1 $C1_WERSJA" { c1_uruchom }
menuentry "Clan C1 - tryb ratunkowy / rescue mode (raport, poprzednia wersja / report, previous version)" { c1_uruchom r }
loopback c1inne /c1/\${c1_inne}.img
if [ -e (c1inne)/c1.efi ]; then
    menuentry "Clan C1 - poprzednia wersja / previous version (\$c1_inne)" { set c1_nowy=\$c1_inne; c1_uruchom }
fi
loopback -d c1inne
CFG

# The EFI partition: FAT32 with 4 KiB clusters; the order of the files fixes where they are —
# grubenv, slot B, slot A, then the rest (the boot files). The same inputs give the same image (obraz_fat).
efi_podpisane
ESP=$USB/esp.img
printf 'Clan C1 %s\n' "$C1_WERSJA" > "$USB/info"
# 0.29.0 (ADR 0108): C1.cer — the key for MokManager — is the first entry of the root folder; the clusters of grubenv and
# the slots stay where they were (an update of the boot files needs that: src/instalator/start.c).
KLUCZ=; if klucz_do_wpisania "$TEST"; then klucz_cfg > "$USB/klucz.cfg"; KLUCZ=$(pliki_klucza "$USB"); fi
# shellcheck disable=SC2046,SC2086 # one "source:target" pair per word (build paths have no spaces)
C1_FAT_PIERWSZY="$C1_WYNIK/c1-sb.cer:/C1.cer" C1_FAT_OPCJE="-F -c 8" obraz_fat "$ESP" "$ESP_MIB" 4b315553 "$USB/grubenv:/boot/grub/grubenv" "$USB/b.img:/c1/b.img" \
    "$USB/a.img:/c1/a.img" "$C1_EFI/shimx64.efi.signed.latest:/EFI/BOOT/BOOTX64.EFI" \
    "$C1_EFI/gcdx64.efi.signed:/EFI/BOOT/grubx64.efi" "$C1_EFI/mmx64.efi:/EFI/BOOT/mmx64.efi" \
    "$USB/info:/.disk/info" "$USB/grub.cfg:/boot/grub/grub.cfg" "$C1_WYNIK/c1-sb.cer:/c1/klucz.cer" \
    $(obrazy_startowe) $KLUCZ

# Where the three files are: FAT32 boot sector (bytes/sector, sectors/cluster, reserved, FATs, FAT size)
# and each file's cluster run (mshowfat "<first-last>"); every file must be one contiguous run.
pole() { od -An -tu"$2" -j"$1" -N"$2" "$ESP" | tr -d ' '; }
BPS=$(pole 11 2) SPC=$(pole 13 1) RES=$(pole 14 2) NFAT=$(pole 16 1) FATSZ=$(pole 36 4)
miejsce() { # $1 = path in the image, $2 = expected size → byte offset
    zakres=$(mshowfat -i "$ESP" "::$1" | sed -n 's/.*<\([0-9]*\)-\([0-9]*\)>$/\1 \2/p; s/.*<\([0-9]*\)>$/\1 \1/p')
    set -- "$1" "$2" $zakres
    [ $# -eq 4 ] || blad "$1 nie leży w jednym kawałku w C1-EFI"
    [ $(( ($4 - $3 + 1) * SPC * BPS )) -ge "$2" ] || blad "$1: zły rozmiar w C1-EFI"
    echo $(( (RES + NFAT * FATSZ + ($3 - 2) * SPC) * BPS ))
}
GENV=$(miejsce /boot/grub/grubenv 1024) A=$(miejsce /c1/a.img $((SLOT_MIB << 20))) B=$(miejsce /c1/b.img $((SLOT_MIB << 20)))
"$PODPISZ" uklad "$ESP" "$GENV" "$A" "$B" $((SLOT_MIB << 20)) || blad "blok układu C1-EFI"
# The manifest of the boot files (ADR 0038): the digest of every file but grubenv and the slots, signed, in slot A.
"$PODPISZ" start "$ESP" || blad "manifest plików startowych (podpisz)"

# 0.10.5 step 2 (ADR 0046): the update package and its signed announcement, from the finished C1-EFI (not for --test)
if [ -z "$TEST" ]; then
PACZKA=$C1_WYNIK/c1-$C1_WERSJA.c1a
OGL=$C1_WYNIK/c1-ogloszenie.bin
OGL2=$C1_WYNIK/c1-ogloszenie2.bin
python3 -I "$C1_REPO/scripts/opisy-wersji.py" --galaz "$C1_GALAZ" "$C1_REPO/CHANGELOG.md" "$C1_WERSJA" > "$USB/opisy.txt" || blad "opisy wersji (CHANGELOG.md)"
NOWA_LINIA=; python3 -I "$C1_REPO/scripts/opisy-wersji.py" --nowa-linia "$C1_REPO/CHANGELOG.md" "$C1_WERSJA" && NOWA_LINIA=nowa-linia
"$WYDANIE" paczka "$ESP" "$PACZKA" || blad "paczka aktualizacji"
# 0.22.0 step 3 (ADR 0090 pkt 8): the branch's flag in the announcement and the catalog; a Beta release has no format 1
# (c1-ogloszenie.bin is for C1 up to 0.12.x, which has no branches)
rm -f "$OGL"; if [ "$C1_GALAZ" = beta ]; then OGL=-; fi
"$WYDANIE" --galaz "$C1_GALAZ" ogloszenie "$PACZKA" "$USB/opisy.txt" "$SOURCE_DATE_EPOCH" "$OGL" "$OGL2" $NOWA_LINIA ||
    blad "ogłoszenie wydania"
# 0.22.0 step 5: signed announcements of both branches for scripts/test-aktualizacja-siec.sh (never released or packed)
if [ "$C1_GALAZ" = beta ]; then
    "$WYDANIE" --galaz glowna ogloszenie "$PACZKA" "$USB/opisy.txt" "$SOURCE_DATE_EPOCH" \
        "$USB/ogloszenie1-test.bin" "$C1_WYNIK/c1-ogloszenie2-glowna-test.bin" $NOWA_LINIA >/dev/null ||
        blad "ogłoszenie Głównej dla testu"
    cp "$OGL2" "$C1_WYNIK/c1-ogloszenie2-beta-test.bin"
else
    cp "$OGL2" "$C1_WYNIK/c1-ogloszenie2-glowna-test.bin"
    "$WYDANIE" --galaz beta ogloszenie "$PACZKA" "$USB/opisy.txt" "$SOURCE_DATE_EPOCH" \
        - "$C1_WYNIK/c1-ogloszenie2-beta-test.bin" $NOWA_LINIA >/dev/null ||
        blad "ogłoszenie Bety dla testu"
fi
# 0.25.0 (ADR 0094): no catalog of the Sklep or application layers in a C1 release — applications have their own
# versions in the c1-sklep release (.github/workflows/sklep.yml, scripts/katalog-sklepu.py); the layers built here
# (scripts/zbuduj-strefe.sh) serve the tests only (scripts/zbuduj-obraz.sh: the test catalogs)
fi

# The disk: GPT with fixed GUIDs, the EFI partition copied in, C1-DANE left as zeros.
rm -f "$WYJSCIE" "$WYJSCIE.xz"
truncate -s $(((1 + ESP_MIB + DANE_MIB + 1) * 1024 * 1024)) "$WYJSCIE"
sfdisk -q "$WYJSCIE" >/dev/null <<TAB || blad "sfdisk"
label: gpt
label-id: 4B310000-0000-4000-8000-000000000001
start=2048, size=$((ESP_MIB * 2048)), type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, uuid=4B310000-0000-4000-8000-0000000000E1, name="C1-EFI"
start=$(((1 + ESP_MIB) * 2048)), size=$((DANE_MIB * 2048)), type=0FC63DAF-8483-4772-8E79-3D69D8477DE4, uuid=4B310000-0000-4000-8000-0000000000D1, name="C1-DANE"
TAB
dd if="$ESP" of="$WYJSCIE" bs=1M seek=1 conv=notrunc,sparse status=none # the empty slot B: no room taken
if [ -n "$TEST" ]; then info "gotowe: $WYJSCIE ($(du -k "$WYJSCIE" | cut -f1) KiB, tylko do testów)"; exit 0; fi
xz -T0 -6 -k "$WYJSCIE"
(cd "$C1_WYNIK" && sha256sum "c1-$C1_WERSJA-usb.img.xz" > "c1-$C1_WERSJA-usb.img.xz.sha256" &&
    sed -i '/  c1-.*\.c1a$\|  c1-ogloszenie\.bin$\|  c1-sklep-.*\.img$/d' SHA256SUMS &&
    sha256sum "c1-$C1_WERSJA.c1a" $([ "$C1_GALAZ" = beta ] || echo c1-ogloszenie.bin) >> SHA256SUMS)
info "gotowe: $WYJSCIE ($(du -k "$WYJSCIE" | cut -f1) KiB), do pobrania: .img.xz ($(du -k "$WYJSCIE.xz" | cut -f1) KiB)"
