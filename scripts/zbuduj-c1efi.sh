#!/bin/sh
# Składa zamknięte jądro C1 (ADR 0022): build/wynik/c1.efi — jądro z wbudowaną linią poleceń i initramfs
# z obrazem rdzenia, podpisane do Secure Boot kluczem C1 (narzedzia/klucz_sb.py: z sekretu C1_KLUCZ_PODPISU,
# bez niego — publiczny klucz deweloperski). Ten jeden plik uruchamia GRUB z pendrive'a, z dysku i z ISO.
# Od 0.13.0 krok 4 (ADR 0059) także build/wynik/c1-test.efi — to samo z logiem na porcie szeregowym, tylko do obrazów
# testów (c1-<wersja>-test.iso i -test-usb.img: scripts/zbuduj-iso.sh, zbuduj-usb.sh --test); wydanie go nie zawiera.
# Buduje w tym samym katalogu co jądro deweloperskie (scripts/zbuduj-jadro.sh): zmienia się kilka plików.
# Wymaga: scripts/zbuduj-jadro.sh i scripts/zbuduj-obraz.sh.
. "$(dirname "$0")/wspolne.sh"

SB=$C1_BUDOWA/gen/sb
[ -f "$C1_WYNIK/rdzen.squashfs.skrot" ] && [ -f "$C1_BUDOWA/initramfs.lista" ] && [ -f "$SB/c1-sb.crt" ] \
    || blad "najpierw zbuduj system: scripts/zbuduj.sh"
for n in sbsign sbverify faketime; do command -v $n >/dev/null || blad "brak $n (scripts/przygotuj-srodowisko.sh)"; done

LISTA=$C1_BUDOWA/c1efi.lista
{ cat "$C1_BUDOWA/initramfs.lista"; printf 'file /rdzen.squashfs %s 0400 0 0\n' "$C1_WYNIK/rdzen.squashfs"; } > "$LISTA"
# 0.13.0 step 4 (ADR 0059): the release's line (jadro/cmdline-wydanie: console=ttynull — nothing on the serial port) plus
# noinitrd (see jadro/c1-zamkniete.config); the test copy c1-test.efi (only in the tests' ISO and USB images, never
# released) adds 8250.nr_uarts=4 console=ttyS0 panic=-1 at the end — the later ones win: the log on the serial port, no
# wait on a panic. The release has no serial port at all (8250.nr_uarts=0, 0.31.0, ADR 0119: the driver finds none).
LINIA="$(cat "$C1_REPO/jadro/cmdline-wydanie") c1.rdzen_skrot=$(cat "$C1_WYNIK/rdzen.squashfs.skrot") noinitrd quiet loglevel=7"
case " $LINIA " in *" console=ttyS"*) blad "jadro/cmdline-wydanie: wydanie bez konsoli na porcie szeregowym (ADR 0059)" ;; esac
case " $LINIA " in *" 8250.nr_uarts=0 "*) ;; *) blad "jadro/cmdline-wydanie: wydanie bez portów szeregowych (8250.nr_uarts=0, ADR 0119)" ;; esac
# SBAT (0.13.0 step 2, ADR 0057): the generation of C1 — the same number nadzorca keeps in the TPM
GENERACJA=$(sed -n 's/^#define C1_GENERACJA \([0-9][0-9]*\)$/\1/p' "$C1_REPO/src/wspolne/c1_tpm.h")
[ -n "$GENERACJA" ] || blad "brak C1_GENERACJA w src/wspolne/c1_tpm.h"
SBAT=$C1_BUDOWA/c1.sbat.csv
{ echo 'sbat,1,SBAT Version,sbat,1,https://github.com/rhboot/shim/blob/main/SBAT.md'
  echo "c1,$GENERACJA,Clan C1,c1,$C1_WERSJA,https://github.com/BantuKingdoms/ClanOS"; } > "$SBAT"
FRAG=$C1_BUDOWA/c1efi.config
# c1.config with the vendor files (zbuduj-jadro.sh) without the options this fragment sets, on or off (both must hold
# exactly what is checked below)
ZMIENIANE=$(sed -n 's/^\(CONFIG_[A-Z0-9_]*\)=.*/\1/p; s/^# \(CONFIG_[A-Z0-9_]*\) is not set$/\1/p' \
    "$C1_REPO/jadro/c1-zamkniete.config" | paste -sd'|')
[ -f "$SB/c1-sb.key" ] || blad "brak klucza Secure Boot (narzedzia/klucz_sb.py — make)"

# zamkniete LINIA WYJSCIE — one closed kernel with this line, signed for Secure Boot (shim → GRUB → c1.efi): Authenticode,
# RSA-2048. A frozen clock makes the signature (its signing time) the same in every build of the same sources (-f: the
# clock stands still; without it, it starts at that time and runs — a second later in a slower build, 0.10.5 step 7).
# Only the line differs between the two: the second build recompiles what reads CONFIG_CMDLINE and links again.
podpisz_efi() { # $1 = the unsigned program, $2 = the signed one
    faketime -f "$(date -u -d "@$SOURCE_DATE_EPOCH" '+%Y-%m-%d %H:%M:%S')" \
        sbsign --key "$SB/c1-sb.key" --cert "$SB/c1-sb.crt" --output "$2" "$1" >/dev/null 2>&1 || blad "sbsign $(basename "$2")"
    sbverify --cert "$SB/c1-sb.crt" "$2" >/dev/null 2>&1 || blad "podpis $(basename "$2") nie przechodzi sprawdzenia"
}
zamkniete() {
    info "$(basename "$2"): zamknięte jądro (linia poleceń i rdzeń w środku)"
    { grep -Ev "^($ZMIENIANE)=|^# ($ZMIENIANE) is not set" "$C1_BUDOWA/jadro-fragment.config"
      sed "s|@LINIA@|$1|; s|@LISTA@|$LISTA|; s|@SBAT@|$SBAT|" "$C1_REPO/jadro/c1-zamkniete.config"; } > "$FRAG"
    make_jadra KCONFIG_ALLCONFIG="$FRAG" allnoconfig >/dev/null
    "$C1_REPO/scripts/sprawdz-konfiguracje-jadra.sh" "$FRAG" "$C1_JADRO_OBJ/.config"
    make_jadra -j"$C1_CPU" bzImage
    cp "$C1_JADRO_OBJ/arch/x86/boot/bzImage" "$2.niepodpisany"
    podpisz_efi "$2.niepodpisany" "$2"
}
# the test copy first: the kernel's build directory ends with the release's configuration (the CI cache keeps it)
zamkniete "$LINIA 8250.nr_uarts=4 console=ttyS0 panic=-1" "$C1_WYNIK/c1-test.efi"
zamkniete "$LINIA" "$C1_WYNIK/c1.efi"
# 0.29.0 (ADR 0108): the probe GRUB uses to see whether Secure Boot knows C1's key (grub_klucz, wspolne.sh)
python3 -I "$C1_REPO/narzedzia/probka_klucza.py" "$C1_WYNIK/klucz.efi.niepodpisany"
podpisz_efi "$C1_WYNIK/klucz.efi.niepodpisany" "$C1_WYNIK/klucz.efi"
rm -f "$C1_WYNIK/klucz.efi.niepodpisany"
rm -f "$SB/c1-sb.key" # never left lying around (regenerated from the secret by the next build)
cp "$SB/c1-sb.cer" "$C1_WYNIK/c1-sb.cer"
(cd "$C1_WYNIK" && sed -i '/  c1\.efi$\|  c1-sb\.cer$/d' SHA256SUMS && sha256sum c1.efi c1-sb.cer >> SHA256SUMS)
info "gotowe: $C1_WYNIK/c1.efi i c1-test.efi ($(du -k "$C1_WYNIK/c1.efi" | cut -f1) KiB, $(grep -q 'C1_SB_PRAWDZIWY 1' "$SB/c1_sb_cert.h" && echo 'klucz wydania' || echo 'klucz deweloperski'))"
