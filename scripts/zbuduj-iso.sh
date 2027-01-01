#!/bin/sh
# Składa obraz ISO C1 do uruchomienia w maszynie wirtualnej (ADR 0010):
#   build/wynik/c1-<wersja>.iso (z --test: c1-<wersja>-test.iso z c1-test.efi — tylko do testów) — UEFI: shim + GRUB podpisane (Ubuntu); BIOS: GRUB El Torito → c1.efi.
# Od 0.7.0 (ADR 0022) cały system to jeden podpisany plik c1.efi: jądro z wbudowaną linią poleceń i initramfs
# z obrazem rdzenia (c1.rdzen=wbudowany, sprawdzanym przez dm-verity), więc obraz nie potrzebuje sterowników
# dysków ani napędów CD. Powtarzalne: te same wejścia = ten sam plik.
# Wymaga: scripts/zbuduj.sh (jądro, programy, obrazy, c1.efi).
. "$(dirname "$0")/wspolne.sh"

# 0.13.0 step 4 (ADR 0059): --test — the same disc with c1-test.efi (the log on the serial port) for the tests in QEMU,
# c1-<version>-test.iso; never released
ISO=$C1_BUDOWA/iso EFI=$C1_WYNIK/c1.efi WYJSCIE=$C1_WYNIK/c1-$C1_WERSJA.iso TEST=
if [ "${1:-}" = --test ]; then ISO=$C1_BUDOWA/iso-test EFI=$C1_WYNIK/c1-test.efi WYJSCIE=$C1_WYNIK/c1-$C1_WERSJA-test.iso TEST=1; fi
[ -f "$EFI" ] || blad "najpierw zbuduj system: scripts/zbuduj.sh"
for n in grub-mkimage xorriso mformat mcopy apt-get dpkg-deb; do command -v $n >/dev/null || blad "brak $n (scripts/przygotuj-srodowisko.sh)"; done

info "obraz ISO $WYJSCIE"
rm -rf "$ISO"; mkdir -p "$ISO/c1" "$ISO/boot/grub/i386-pc" "$ISO/.disk"
# 0.7.0 (ADR 0022): the whole system is one signed file, c1.efi (command line and core inside)
cp "$EFI" "$ISO/c1/c1.efi"
{ grub_poczatek; cat <<CFG; } > "$ISO/boot/grub/grub.cfg"
$(! klucz_do_wpisania "$TEST" || grub_klucz)
c1_obraz_startowy
echo ""
menuentry "Clan C1 $C1_WERSJA" {
    linux /c1/c1.efi
}
CFG
printf 'Clan C1 %s\n' "$C1_WERSJA" > "$ISO/.disk/info"
obrazy_startowe | while IFS=: read -r zrodlo cel; do mkdir -p "$ISO$(dirname "$cel")" && cp "$zrodlo" "$ISO$cel"; done

# UEFI: shim + GRUB signed by Microsoft / Canonical (efi_podpisane, wspolne.sh) in a FAT image, with C1's key for
# MokManager; GRUB takes MokManager and the card with the steps from the disc (ADR 0108).
efi_podpisane
if klucz_do_wpisania "$TEST"; then
    klucz_cfg > "$C1_BUDOWA/klucz.cfg"
    for para in $(pliki_klucza "$C1_BUDOWA") "$C1_EFI/mmx64.efi:/EFI/BOOT/mmx64.efi"; do
        mkdir -p "$ISO$(dirname "${para#*:}")" && cp "${para%%:*}" "$ISO${para#*:}"
    done
fi
C1_FAT_PIERWSZY="$C1_WYNIK/c1-sb.cer:/C1.cer" obraz_fat "$ISO/efi.img" 8 4b314953 "$C1_EFI/shimx64.efi.signed.latest:/EFI/BOOT/BOOTX64.EFI" \
    "$C1_EFI/gcdx64.efi.signed:/EFI/BOOT/grubx64.efi"
# BIOS: GRUB's El Torito image (not a PE file, nothing to sign) with the modules built in; it finds
# the disc by /.disk/info like the UEFI one.
cat > "$C1_BUDOWA/iso-bios.cfg" <<'CFG'
search --no-floppy --file --set=root /.disk/info
set prefix=($root)/boot/grub
configfile $prefix/grub.cfg
CFG
grub-mkimage -O i386-pc-eltorito -o "$ISO/boot/grub/i386-pc/eltorito.img" -c "$C1_BUDOWA/iso-bios.cfg" -p /boot/grub \
    biosdisk iso9660 part_msdos part_gpt search search_fs_file configfile normal linux echo test all_video gfxterm vbe \
    video_bochs png gfxterm_background smbios regexp >"$C1_BUDOWA/iso.log" 2>&1 || { cat "$C1_BUDOWA/iso.log"; blad "grub-mkimage (BIOS)"; }

find "$ISO" -exec touch -h -d "@$SOURCE_DATE_EPOCH" {} +
rm -f "$WYJSCIE"
# Hybrid image (CD and USB stick, BIOS and UEFI) like grub-mkrescue, but with the signed EFI files and
# fixed dates/GUIDs: the same inputs give the same ISO.
DATA=$(date -u -d "@$SOURCE_DATE_EPOCH" +%Y%m%d%H%M%S00)
xorriso -as mkisofs -graft-points --modification-date="$DATA" -V C1 \
    -b boot/grub/i386-pc/eltorito.img -no-emul-boot -boot-load-size 4 -boot-info-table --grub2-boot-info \
    --grub2-mbr /usr/lib/grub/i386-pc/boot_hybrid.img --efi-boot efi.img -efi-boot-part --efi-boot-image \
    --protective-msdos-label -o "$WYJSCIE" -r --sort-weight 0 / --sort-weight 1 /boot "$ISO" \
    -- -volume_date all_file_dates "=$SOURCE_DATE_EPOCH" -volume_date uuid "$DATA" \
    -boot_image any gpt_disk_guid=volume_date_uuid >>"$C1_BUDOWA/iso.log" 2>&1 || { cat "$C1_BUDOWA/iso.log"; blad "xorriso"; }
[ "$EFI" != "$C1_WYNIK/c1.efi" ] || (cd "$C1_WYNIK" && sha256sum "c1-$C1_WERSJA.iso" > "c1-$C1_WERSJA.iso.sha256")
info "gotowe: $WYJSCIE ($(du -k "$WYJSCIE" | cut -f1) KiB)"
