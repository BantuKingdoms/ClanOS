# Wspólne ustawienia skryptów C1 (dołączane przez `. scripts/wspolne.sh`).
set -eu
C1_REPO=$(cd "$(dirname "$0")/.." && pwd)
C1_BUDOWA=${C1_BUDOWA:-$C1_REPO/build}
C1_WYNIK=$C1_BUDOWA/wynik
C1_WERSJA=$(cat "$C1_REPO/VERSION")
# 0.22.0 krok 3 (ADR 0090 pkt 6): gałąź aktualizacji, dla której jest ta budowa — ze zmiennej (CI), domyślnie Główna;
# Makefile czyta ją z otoczenia (C1_GALAZ_BUDOWY), narzędzie wydania oznacza nią ogłoszenie i katalog Sklepu
C1_GALAZ=${C1_GALAZ:-glowna}
case $C1_GALAZ in glowna | beta) ;; *) printf '[c1] BŁĄD: C1_GALAZ: glowna albo beta, nie „%s”\n' "$C1_GALAZ" >&2; exit 1 ;; esac
export C1_GALAZ
. "$C1_REPO/jadro/wersja.env"
C1_JADRO_ZRODLA=$C1_BUDOWA/zrodla/linux-$C1_JADRO_WERSJA
C1_JADRO_OBJ=$C1_BUDOWA/jadro-obj
C1_STREFA_OBJ=$C1_BUDOWA/jadro-strefy-obj  # 0.10.0 (ADR 0042): the zone kernel, the same sources
C1_NAGLOWKI=$C1_BUDOWA/naglowki
# 0.14.0 krok 1 (ADR 0066): obrazy stref w miejscu A/B zaraz za c1.efi, w tej kolejności (obraz bazowy, warstwa
# przeglądarki) — build/wynik/strefa-<nazwa>.img z tabeli strefy/<nazwa>.txt (scripts/zbuduj-strefe.sh)
C1_OBRAZY_STREF="baza przegladarka"
# Stały znacznik czasu = powtarzalne wyniki (data ostatniego commita, a bez gita: 0).
SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-$(git -C "$C1_REPO" log -1 --format=%ct 2>/dev/null || echo 0)}
export SOURCE_DATE_EPOCH
C1_CPU=$(nproc 2>/dev/null || echo 2)
info() { printf '[c1] %s\n' "$*"; }
blad() { printf '[c1] BŁĄD: %s\n' "$*" >&2; exit 1; }
# zamknij_qemu GNIAZDO PID — maszyna testowa: „quit” przez monitor (albo kill, gdy nie odpowiada); czeka na koniec.
zamknij_qemu() {
    python3 -I "$C1_REPO/testy/qemu/c1qemu.py" zamknij "$1" || kill "$2" 2>/dev/null || true
    wait "$2" 2>/dev/null || true
}
# log_c1 PLIK — log z portu szeregowego bez komunikatów jądra wpisanych w środek wiersza C1 (jeden strumień; jak
# WTRACENIE w c1qemu.py): „C1-NADZORCA: partycja danych [ 2.79] sda: sda1 sda2⏎C1-DANE otwarta…” → jeden wiersz C1.
# Skrypty, które sprawdzają log grep-em, czytają go przez tę funkcję (test-m5, CI przebieg 214).
log_c1() { python3 -I "$C1_REPO/testy/qemu/c1qemu.py" log "$1" 2>/dev/null; }
# serwer_8443 — serwer HTTPS testów na „routerze” QEMU słucha na 127.0.0.1:8443 (strefa pobierania zna tylko ten adres:
# src/strefa/gosc/pobieranie.c); testy, które go mają (test-aktualizacja-siec, od 0.14.0 krok 1b test-sklep), biorą tę
# blokadę na cały przebieg — w CI idą po kilka naraz (CI przebieg 451: „Address already in use”). Zwalnia się sama
# z końcem skryptu (fd 9 dziedziczą tylko jego procesy).
serwer_8443() {
    mkdir -p "$C1_BUDOWA/testy"
    exec 9>"$C1_BUDOWA/testy/serwer-8443.blokada"
    flock 9 || blad "blokada serwera testowego 8443"
}
# (ADR 0021): dm-verity hash tree appended to a SquashFS image (data padded to 4 KiB blocks, the
# tree right after it, no superblock); the root hash goes to PLIK.skrot (c1.rdzen_skrot=… on the
# kernel command line). Fixed salt: the same image gives the same bytes and the same root hash.
C1_VERITY_SOL=4b31207264657a656e2056657269747920736f6c00000000000000000000000000
verity() { # $1 = plik SquashFS (rozszerzany w miejscu)
    command -v veritysetup >/dev/null || blad "brak veritysetup (scripts/przygotuj-srodowisko.sh: cryptsetup-bin)"
    _rozm=$(stat -c %s "$1"); _bloki=$(( (_rozm + 4095) / 4096 ))
    truncate -s $((_bloki * 4096)) "$1"
    veritysetup format --no-superblock --hash-offset=$((_bloki * 4096)) --data-blocks="$_bloki" \
        --data-block-size=4096 --hash-block-size=4096 --salt="$C1_VERITY_SOL" "$1" "$1" > "$1.verity.log" 2>&1 \
        || { cat "$1.verity.log"; blad "veritysetup: $1"; }
    sed -n 's/^Root hash:[[:space:]]*\([0-9a-f]\{64\}\)$/\1/p' "$1.verity.log" > "$1.skrot"
    rm -f "$1.verity.log"
    [ "$(wc -c < "$1.skrot")" -eq 65 ] || blad "veritysetup: brak skrótu głównego dla $1"
}

# Test battery for QEMU (testy/acpi/bateria.asl → ACPI table): $1 = state (1 discharging,
# 2 charging), $2 = AC adapter online (0/1), $3 = output .aml file, $4 = mWh the charge grows by on every read
# (0.13.5 step 3; default 0).
bateria_aml() {
    sed "s/@STAN@/$1/; s/@ZASILACZ@/$2/; s/@WZROST@/${4:-0}/" "$C1_REPO/testy/acpi/bateria.asl" > "${3%.aml}.asl"
    iasl -p "${3%.aml}" "${3%.aml}.asl" >/dev/null 2>&1 || blad "iasl: nie udało się skompilować ${3%.aml}.asl"
}
# The kernel's make (scripts/zbuduj-jadro.sh, zbuduj-c1efi.sh), reproducible: fixed user, host, version and
# time in the kernel; the latent_entropy plugin draws its constants on every build without -frandom-seed
# (scripts/gcc-plugins/latent_entropy_plugin.c: get_random_seed) — a fixed seed gives the same kernel.
make_jadra() {
    make_jadra_w "$C1_JADRO_OBJ" "$@"
}
# make_jadra_w DIR …: the kernel build in object directory DIR (the C1 kernel or the zone kernel)
make_jadra_w() {
    obj=$1; shift
    KBUILD_BUILD_USER=c1 KBUILD_BUILD_HOST=c1-budowa KBUILD_BUILD_VERSION=1 \
    KBUILD_BUILD_TIMESTAMP=$(date -u -d "@$SOURCE_DATE_EPOCH" '+%Y-%m-%d %H:%M:%S UTC') \
        make -s -C "$C1_JADRO_ZRODLA" O="$obj" ARCH=x86_64 KCFLAGS=-frandom-seed=c1-"$C1_JADRO_WERSJA" "$@"
}

# latka_jadra NUMER — 0, gdy jądro tej budowy ma tę łatkę C1 (jadro/latki/, 0.31.0, ADR 0119): test tego, co łatka daje,
# bez niej sprawdza zachowanie zwykłego jądra — pominięta łatka nie zatrzymuje aktualizacji jądra.
latka_jadra() { grep -Eq "^$1$(printf '\t')(jest|w-linuksie)$(printf '\t')" "$C1_WYNIK/latki-jadra.txt" 2>/dev/null; }

# The start of every C1 grub.cfg (ISO and stick): no menu, the graphics mode, the boot screen settings.
grub_poczatek() {
    start=$C1_BUDOWA/gen/start
    [ -f "$start/tryby.txt" ] && [ -f "$start/tryby-vm.txt" ] || blad "brak obrazów startowych: make"
    cat <<CFG
# Clan C1 $C1_WERSJA — start bez menu. Tryb graficzny ustawia GRUB (UEFI GOP albo VESA),
# jądro przejmuje go sterownikiem simpledrm. 0.20.7: tryby z tabeli (narzedzia/ekran_startowy.c), każdy z własnym
# obrazem startowym w dokładnie tym rozmiarze — ostry znak i napis bez rozciągania na każdym ekranie. Komputer: od
# największego — firmware daje tryb panelu i mniejsze, więc pierwszy pasujący to zwykle tryb panelu (X230: 1366x768,
# Zephyrus: 2560x1600). Maszyna wirtualna (SMBIOS): jak przed 0.20.7, od 1280x800 — jej firmware daje wiele większych
# trybów, a bez sterownika C1 (simpledrm) cały C1 zostaje w trybie GRUB-a. Żaden nie pasuje: "auto" i start.png.
set timeout=0
set timeout_style=hidden
insmod all_video
insmod gfxterm
set gfxpayload=keep
insmod png
# One mode at a time: gfxterm adds ";auto" to gfxmode, so "WxH" alone always succeeds (in some mode). The invalid entry
# "x" after the mode stops GRUB before that fallback: a mode the firmware does not have fails, and c1_ekran is the mode
# really set (checked in QEMU: OVMF, GRUB 2.12). The errors go to the text console: black on black. GRUB 2.12's EFI
# console takes a colour only after its first character (term/efi/console.c sets text_mode after the cached colour), so
# an empty line first — without it every mode the firmware lacked left a grey "error: …" line before the logo (#16).
# Another one after the colour: a serial console (QEMU tests) gets the colour as an ANSI sequence without a line end, and
# c1qemu.py would take the kernel's first lines behind it for lines cut into the middle of another.
echo ""
set color_normal=black/black
echo ""
set c1_ekran=
smbios --type 1 --get-string 4 --set c1_producent
smbios --type 1 --get-string 5 --set c1_model
if regexp 'QEMU|VirtualBox|innotek|VMware|Virtual Machine|Parallels|Xen|KVM|Bochs|BHYVE' "\$c1_producent \$c1_model"; then
    for c1_t in $(cat "$start/tryby-vm.txt"); do
        set gfxmode="\$c1_t,x"
        if terminal_output gfxterm; then set c1_ekran=\$c1_t; break; fi
    done
else
    for c1_t in $(cat "$start/tryby.txt"); do
        set gfxmode="\$c1_t,x"
        if terminal_output gfxterm; then set c1_ekran=\$c1_t; break; fi
    done
fi
if [ -z "\$c1_ekran" ]; then
    set gfxmode=auto
    terminal_output gfxterm
fi
# Boot screen (0.5.8): the C1 mark on black; the kernel keeps it until the desktop's first frame.
# GRUB draws the picture only when something is written (echo, after c1_obraz_startowy); black text on black (set after
# terminal_output, which resets the colours) hides its cursor.
set color_normal=black/black
function c1_obraz_startowy {
    if [ -n "\$c1_ekran" -a -f "/boot/grub/ekran/\$c1_ekran.png" ]; then
        background_image -m normal "/boot/grub/ekran/\$c1_ekran.png"
    else
        background_image -m stretch /boot/grub/start.png
    fi
}
CFG
}

# The boot pictures (0.20.7) for obraz_fat: "source:/boot/grub/…" pairs — start.png and ekran/WxH.png of every mode.
obrazy_startowe() {
    start=$C1_BUDOWA/gen/start
    echo "$start/start.png:/boot/grub/start.png"
    for t in $(cat "$start/tryby.txt"); do echo "$start/$t.png:/boot/grub/ekran/$t.png"; done
}

# Signed EFI boot loader from Ubuntu (0.5.6): shim (signed by Microsoft) + GRUB for removable media
# (gcdx64, signed by Canonical; finds its medium by /.disk/info, reads /boot/grub/grub.cfg). Our own
# unsigned GRUB images were flagged by Windows Defender as "Trojan:Win32/Sabsik!ml". The packages
# are only unpacked (apt checks their hashes against the signed archive), never installed.
# MokManager (mmx64.efi, signed by Canonical) enrols the C1 key for Secure Boot (0.7.0, ADR 0022).
# Sets C1_EFI (directory with shimx64.efi.signed.latest, gcdx64.efi.signed, mmx64.efi and wersje.txt).
efi_podpisane() {
    C1_EFI=$C1_BUDOWA/pobrane/efi
    [ -f "$C1_EFI/gcdx64.efi.signed" ] && [ -f "$C1_EFI/shimx64.efi.signed.latest" ] && [ -f "$C1_EFI/mmx64.efi" ] && return 0
    mkdir -p "$C1_EFI"
    (cd "$C1_EFI" && rm -f ./*.deb && apt-get download shim-signed grub-efi-amd64-signed >/dev/null 2>&1) \
        || blad "nie udało się pobrać shim-signed / grub-efi-amd64-signed (apt)"
    rm -rf "$C1_EFI/x"; mkdir -p "$C1_EFI/x"
    for deb in "$C1_EFI"/*.deb; do dpkg-deb -x "$deb" "$C1_EFI/x"; done
    cp "$C1_EFI/x/usr/lib/shim/shimx64.efi.signed.latest" "$C1_EFI/x/usr/lib/grub/x86_64-efi-signed/gcdx64.efi.signed" \
        "$C1_EFI/x/usr/lib/shim/mmx64.efi" "$C1_EFI/"
    (cd "$C1_EFI" && ls ./*.deb > wersje.txt)
}

# Secure Boot that does not know C1's key yet (0.29.0, ADR 0108): GRUB finds it out by itself and shows a card saying what
# to press, then shim's MokManager. The key of a developer build is public, so only a release — and the images of the
# tests ($1 = 1) — offers it.
klucz_do_wpisania() { [ "${1:-}" = 1 ] || grep -q 'C1_SB_PRAWDZIWY 1' "$C1_BUDOWA/gen/sb/c1_sb_cert.h"; }

# For grub.cfg, before anything is written or started: /c1/klucz.efi (narzedzia/probka_klucza.py) is a tiny program signed
# with C1's key. shim refuses to load it = this computer does not know the key; the system itself may still be fine, so
# this is not c1_nie_moze. GRUB's own variable "lockdown" is "y" only with Secure Boot on.
grub_klucz() {
    cat <<'CFG'
if [ "$lockdown" = y ]; then
    if chainloader /c1/klucz.efi; then true; else
        set c1_karta=pl
        if [ "$c1_jezyk" = a ]; then set c1_karta=en; fi
        export c1_karta c1_ekran gfxmode
        configfile /boot/grub/klucz.cfg
    fi
fi
CFG
}

# /boot/grub/klucz.cfg: the card (a gfxmenu theme that is one picture: with Secure Boot GRUB loads no fonts from the disk)
# over a menu that is not drawn. The arrows still move its selection, so Enter means "go on" on many entries. The letters are
# those of the card's footer (narzedzia/ekran_klucza.c); e and c belong to GRUB (its editor and command line — "superusers"
# without a password closes both). The line on the text console, black on black, is for scripts/test-m6.sh.
klucz_cfg() {
    printf '# Clan C1 %s — Secure Boot nie zna klucza C1: karta z instrukcją i MokManager (ADR 0108)\n' "$C1_WERSJA"
    cat <<'CFG'
set superusers=c1
export superusers
terminal_output console
set color_normal=black/black
echo ""
echo "Clan C1: Secure Boot bez klucza C1, karta $c1_karta"
function c1_mok {
    terminal_output console
    set color_normal=black/black
    chainloader /EFI/BOOT/mmx64.efi
    boot
    configfile /boot/grub/klucz.cfg
}
if terminal_output gfxterm; then
    set color_normal=black/black
    set c1_karta_px=100
    if regexp --set=1:c1_w --set=2:c1_h '^([0-9]+)x([0-9]+)$' "$c1_ekran"; then
CFG
    # the smallest first: the last one that fits stays
    sort -n "$C1_BUDOWA/gen/start/klucz/rozmiary.txt" | while read -r nazwa w h; do
        printf '        if [ "$c1_w" -ge %s -a "$c1_h" -ge %s ]; then set c1_karta_px=%s; fi\n' "$w" "$h" "$nazwa"
    done
    cat <<'CFG'
    fi
    set theme=/boot/grub/klucz/klucz-$c1_karta-$c1_karta_px.txt
    set timeout=-1
    set default=0
    for c1_i in 1 2 3 4 5 6 7 8 9 10 11 12; do menuentry "Clan C1" --unrestricted { c1_mok }; done
    menuentry "Polski / English" --hotkey=l --unrestricted {
        if [ "$c1_karta" = pl ]; then set c1_karta=en; else set c1_karta=pl; fi
        configfile /boot/grub/klucz.cfg
    }
    menuentry "BIOS" --hotkey=b --unrestricted { fwsetup }
    menuentry "Wylacz komputer" --hotkey=w --unrestricted { halt }
    menuentry "Shut down" --hotkey=s --unrestricted { halt }
    menuentry "Clan C1" --unrestricted { c1_mok }
else
    set color_normal=white/black
    echo "Secure Boot nie zna jeszcze klucza C1. Zaraz pojawi sie niebieski ekran MokManager - wybierz na nim kolejno:"
    echo "Secure Boot does not know C1's key yet. The blue MokManager screen comes next - choose there, one by one:"
    echo ""
    echo "  1. Press any key to perform MOK management (10 s)    2. Enroll key from disk    3. C1-EFI    4. C1.cer"
    echo "  5. Continue    6. Yes    7. Reboot"
    echo ""
    echo "Enter: dalej / continue"
    read c1_x
    c1_mok
fi
CFG
}

# The files of the above for obraz_fat, "source:target" pairs ($1 — the directory with klucz.cfg)
pliki_klucza() {
    echo "$1/klucz.cfg:/boot/grub/klucz.cfg" "$C1_WYNIK/klucz.efi:/c1/klucz.efi"
    for p in "$C1_BUDOWA"/gen/start/klucz/klucz-*; do echo "$p:/boot/grub/klucz/$(basename "$p")"; done
}

# A FAT image of `$2` MiB at `$1` holding the files given as "source:destination" pairs; created
# before mformat (otherwise mformat writes uninitialised memory into the last sector), fixed volume
# serial `$3`, file dates = SOURCE_DATE_EPOCH: the same inputs give the same image.
# C1_FAT_PIERWSZY = "source:/NAME": this file's entry comes first in the root folder (MokManager lists it at the top:
# Enter is enough), its contents last — the other files stay on the clusters they have without it. An empty file holds
# the place until the end.
obraz_fat() {
    plik=$1 mib=$2 numer=$3; shift 3
    rm -f "$plik"; truncate -s "${mib}M" "$plik"
    # shellcheck disable=SC2086 # C1_FAT_OPCJE: extra mformat options (e.g. "-F -c 8": FAT32, 4 KiB clusters)
    mformat -i "$plik" -T $((mib * 2048)) -N "$numer" -v C1-EFI ${C1_FAT_OPCJE:-} :: || blad "mformat $plik"
    pierwszy=${C1_FAT_PIERWSZY:-}
    if [ -n "$pierwszy" ]; then
        : > "$C1_BUDOWA/fat.tmp"; touch -d "@$SOURCE_DATE_EPOCH" "$C1_BUDOWA/fat.tmp"
        mcopy -m -i "$plik" "$C1_BUDOWA/fat.tmp" "::${pierwszy#*:}" || blad "mcopy ${pierwszy#*:}"
    fi
    for para in "$@"; do
        zrodlo=${para%%:*} cel=${para#*:}
        katalog=$(dirname "$cel")
        d=; for czesc in $(echo "$katalog" | tr '/' ' '); do
            d=$d/$czesc; mmd -D s -i "$plik" "::$d" 2>/dev/null || true
        done
        cp "$zrodlo" "$C1_BUDOWA/fat.tmp" && touch -d "@$SOURCE_DATE_EPOCH" "$C1_BUDOWA/fat.tmp"
        mcopy -m -i "$plik" "$C1_BUDOWA/fat.tmp" "::$cel" || blad "mcopy $cel"
    done
    if [ -n "$pierwszy" ]; then
        cel=${pierwszy#*:}
        mdel -i "$plik" "::$cel" || blad "mdel $cel"
        cp "${pierwszy%%:*}" "$C1_BUDOWA/fat.tmp" && touch -d "@$SOURCE_DATE_EPOCH" "$C1_BUDOWA/fat.tmp"
        mcopy -m -i "$plik" "$C1_BUDOWA/fat.tmp" "::$cel" || blad "mcopy $cel"
        mdir -b -i "$plik" :: | head -n 1 | grep -qx "::$cel" || blad "$cel nie jest pierwszy w katalogu głównym"
    fi
    rm -f "$C1_BUDOWA/fat.tmp"
}
