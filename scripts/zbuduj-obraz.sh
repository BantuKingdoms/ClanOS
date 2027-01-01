#!/bin/sh
# Buduje programy C1 i składa z nich obrazy startowe:
#   build/wynik/initramfs.cpio     — /init (c1-initramfs) + /dev/console, bez kompresji
#   build/wynik/rdzen.squashfs     — obraz /rdzen: init, system/ (nadzorca i usługi z C1_SYSTEM), katalogi jadro/
#   build/wynik/rdzen-test.squashfs — to samo + program testowy jako /rdzen/system/test-systemu i obraz strefy próbnej
#                                     (/rdzen/strefy/probna.img: /init = gosc; 0.10.0, ADR 0042)
#   w obu: skrót obrazu strefy przeglądarki /rdzen/strefy/przegladarka.skrot (sam obraz od 0.10.9 krok 4 leży poza rdzeniem,
#          w miejscu A/B za c1.efi — scripts/zbuduj-strefe.sh, zbuduj-usb.sh; ADR 0050)
#          i pusty dysk strefy /rdzen/strefy/dysk.img (ext4 2 GiB, prawie same zera; 0.10.0 krok 5 — dysk sesji, która
#          pamięta: kawałek, którego strefa jeszcze nie zapisała, VMM czyta stąd)
# Wymaga zbudowanego jądra (scripts/zbuduj-jadro.sh: nagłówki i gen_init_cpio) i biblioteki C (scripts/zbuduj-musl.sh;
# make zbuduje ją sam, gdy jej brak).
. "$(dirname "$0")/wspolne.sh"

GEN_CPIO=$C1_JADRO_OBJ/usr/gen_init_cpio
[ -x "$GEN_CPIO" ] && [ -d "$C1_NAGLOWKI/include" ] || blad "najpierw zbuduj jądro: scripts/zbuduj-jadro.sh"

info "programy C1 (musl, statycznie)"
make -s -j"$C1_CPU" -C "$C1_REPO" BUDOWA="$C1_BUDOWA" NAGLOWKI="$C1_NAGLOWKI/include"
"$C1_REPO/scripts/sprawdz-binaria.sh" --fortify "$C1_BUDOWA/obj/proba_fortify" "$C1_BUDOWA"/bin/*
"$C1_REPO/scripts/sprawdz-ioctle.py" "$C1_BUDOWA/obj/wypisz_ioctle" "$C1_BUDOWA/bin"
"$C1_REPO/scripts/sprawdz-wywolania.py" "$C1_BUDOWA/obj/wypisz_wywolania" "$C1_BUDOWA/obj"
# 0.10.0 step 2 (ADR 0043): the browser zone's image (Debian's packages + our gosc, kompozytor, przekaznik); 0.10.9 step 6:
# with our Mesa (fast graphics — scripts/zbuduj-mese.sh); 0.13.2 step 2: with our FFmpeg (H.264 — scripts/zbuduj-ffmpeg.sh)
"$C1_REPO/scripts/zbuduj-mese.sh"
"$C1_REPO/scripts/zbuduj-ffmpeg.sh"
"$C1_REPO/scripts/zbuduj-strefe.sh"
"$C1_REPO/scripts/zbuduj-sterowniki.sh"

info "initramfs.cpio"
cat > "$C1_BUDOWA/initramfs.lista" <<LISTA
dir /dev 0755 0 0
nod /dev/console 0600 0 0 c 5 1
dir /proc 0755 0 0
dir /nowy_korzen 0755 0 0
file /init $C1_BUDOWA/bin/c1-initramfs 0500 0 0
LISTA
"$GEN_CPIO" -t "$SOURCE_DATE_EPOCH" "$C1_BUDOWA/initramfs.lista" > "$C1_WYNIK/initramfs.cpio"

# 0.10.0 step 5 (T11): the empty disk of a zone that remembers — ext4 of 2 GiB (it grows in the zone: gosc/dysk_rosnie.c),
# made here so that no zone needs mkfs; reproducible: a fixed UUID and hash seed, the time from SOURCE_DATE_EPOCH, no
# mke2fs.conf of the build computer (every feature named), inode tables and the journal written now (zeros).
pusty_dysk_strefy() { # $1 = plik wynikowy
    rm -f "$1"; truncate -s 2G "$1"
    MKE2FS_CONFIG=/dev/null E2FSPROGS_FAKE_TIME=$SOURCE_DATE_EPOCH mke2fs -q -F -b 4096 -I 256 -i 16384 -m 0 -J size=16 \
        -L c1-dane -U 4b315f64-616e-6500-0000-000000000001 \
        -O has_journal,extent,huge_file,flex_bg,metadata_csum,64bit,dir_nlink,extra_isize,sparse_super,large_file,filetype,dir_index,ext_attr,^resize_inode \
        -E hash_seed=4b315f64-616e-6500-0000-000000000002,lazy_itable_init=0,lazy_journal_init=0,root_owner=0:0,nodiscard \
        "$1" 2>/dev/null || blad "mke2fs: pusty dysk strefy"
    chmod 0444 "$1"
}
pusty_dysk_strefy "$C1_WYNIK/strefa-dysk.img"

# Drzewo /rdzen: tylko to, co potrzebne. Uprawnienia ustawiane jawnie, właściciel root (-all-root).
# ADR 0073: the base image's compatibility (Debian's release, the base's package names) — in the core and in every catalog
python3 -I "$C1_REPO/scripts/zgodnosc-bazy.py" > "$C1_WYNIK/strefa-baza.zgodnosc" || blad "zgodność obrazu bazowego"
przygotuj_rdzen() { # $1 = katalog docelowy, $2 = plik skrótu obrazu sterowników
    rm -rf "$1"; mkdir -p "$1/jadro/dev" "$1/jadro/proc" "$1/jadro/sys" "$1/jadro/sterowniki" "$1/system" "$1/aplikacje" "$1/strefy"
    install -m 0555 "$C1_BUDOWA/bin/init" "$1/init"
    uslugi=$(sh "$C1_REPO/scripts/uslugi-systemu.sh") || blad "spis usług systemu (C1_SYSTEM)"
    for p in nadzorca ladowacz strefa lacznik $uslugi; do install -m 0555 "$C1_BUDOWA/bin/$p" "$1/system/$p"; done
    install -m 0444 "$2" "$1/jadro/sterowniki.skrot"
    # 0.10.0 (ADR 0042 T5): the zone kernel — data for the VMM (read, never executed by C1); since 0.10.9 step 4 (ADR 0050)
    # only the browser image's line (root hash, sizes): the image itself lies in the system slot, nadzorca finds it;
    # since 0.14.0 step 1 (ADR 0066) the lines of the base image and of the browser's layer
    install -m 0444 "$C1_WYNIK/strefa-jadro" "$1/strefy/jadro"
    for n in $C1_OBRAZY_STREF; do install -m 0444 "$C1_WYNIK/strefa-$n.skrot" "$1/strefy/$n.skrot"; done # 0.14.0 step 1
    install -m 0444 "$C1_WYNIK/strefa-baza.zgodnosc" "$1/strefy/baza.zgodnosc" # ADR 0073: what the Sklep's images need
    cp --sparse=always "$C1_WYNIK/strefa-dysk.img" "$1/strefy/dysk.img" && chmod 0444 "$1/strefy/dysk.img"
    install -d -m 0755 "$1/czcionki" && install -m 0444 "$C1_WYNIK/znaki" "$1/czcionki/znaki" # 0.31.0 (ADR 0123)
    # Built-in native applications; signed application images come with M10 (/aplikacje).
    for d in "$C1_REPO"/src/aplikacje/*/; do p=$(basename "$d"); install -m 0555 "$C1_BUDOWA/bin/$p" "$1/aplikacje/$p"; done
    chmod 0755 "$1" "$1/jadro" "$1/jadro/dev" "$1/jadro/proc" "$1/jadro/sys" "$1/jadro/sterowniki" "$1/system" "$1/aplikacje" "$1/strefy"
}
# The image of the test zone (0.10.0 step 1): gosc as /init and the mount points it uses (and the relay, 0.10.5 step 5);
# SquashFS like the core.
obraz_strefy_probnej() { # $1 = plik wynikowy
    d=$C1_BUDOWA/strefa-probna
    rm -rf "$d"; mkdir -p "$d/dev" "$d/proc" "$d/sys" "$d/tmp" "$d/dane" "$d/usr/lib/c1"
    install -m 0555 "$C1_BUDOWA/bin/gosc" "$d/init"
    install -m 0555 "$C1_BUDOWA/bin/przekaznik" "$d/usr/lib/c1/" # 0.10.5 step 5: the test of Raptor Bridge (gosc/most.c)
    chmod 0755 "$d" "$d/dev" "$d/proc" "$d/sys" "$d/tmp" "$d/dane" "$d/usr" "$d/usr/lib" "$d/usr/lib/c1"
    rm -f "$1"
    mksquashfs "$d" "$1" -quiet -no-progress -noappend -comp zstd -all-root -no-xattrs >/dev/null
    chmod 0444 "$1"
}
# 0.14.0 step 1b (ADR 0066 pkt 4): the test application from the Sklep — its layer (a SquashFS over the base image: one
# file of DANE_KIB KiB, bytes (i*7 + i/4096) mod 251, gosc reads it through; a short text), with its dm-verity tree as
# every zone image. The image itself is served by the test server of scripts/test-sklep.sh (build/wynik/
# strefa-aplikacja-probna.img) with the catalog of the Sklep that names its line (strefa-aplikacja-probna.img.linia;
# 0.14.0 step 2a: the test server's catalog — until step 1b the line was in the test core). Reproducible as the others.
# 0.14.0 step 2b: $2 = the version of the test image (1, 2 — an update: the bytes (i*7 + i/4096 + version-1) mod 251)
warstwa_aplikacji_probnej() { # $1 = plik wynikowy, $2 = wersja obrazu
    d=$C1_BUDOWA/strefa-aplikacja-probna
    rm -rf "$d"; mkdir -p "$d/c1-proba"
    python3 -I -c 'import sys
n, w = int(sys.argv[2]) * 1024, int(sys.argv[3]) - 1
open(sys.argv[1], "wb").write(bytes((i * 7 + i // 4096 + w) % 251 for i in range(n)))' "$d/c1-proba/dane" 3072 "$2"
    printf 'Aplikacja próbna C1 — warstwa ze Sklepu (test).\n' > "$d/c1-proba/opis"
    # 0.26.0 (ADR 0097): its program, as one of Debian's packages would lie in a layer (C1_APL_STREFY: WARSTWA)
    install -m 0555 "$C1_BUDOWA/obj/okno-probne" "$d/c1-proba/okno"
    chmod 0755 "$d" "$d/c1-proba"; chmod 0444 "$d/c1-proba/dane" "$d/c1-proba/opis"
    touch -h -d "@$SOURCE_DATE_EPOCH" "$d" "$d"/c1-proba "$d"/c1-proba/*
    rm -f "$1"
    # -noD: the file's data uncompressed — the image has several pieces of skarbiec and a tree of two levels
    mksquashfs "$d" "$1" -quiet -no-progress -noappend -comp zstd -noD -all-root -no-xattrs >/dev/null
    bloki=$(( ($(stat -c %s "$1") + 4095) / 4096 ))
    verity "$1"
    printf '%s %s %s 0\n' "$(cat "$1.skrot")" "$bloki" "$(stat -c %s "$1")" > "$1.linia"
    rm -f "$1.skrot"
}

# The build id (0.7.0, ADR 0022): 128 bits of SHA-256 over the names and contents of every file of the core.
# The slot manifest carries the same id: nadzorca confirms a new slot only when it is the very build it runs.
wydanie() { # $1 = katalog rdzenia
    (cd "$1" && find . -type f ! -path ./system/wydanie | LC_ALL=C sort | while IFS= read -r f; do
        printf '%s\n' "$f"; cat "$f"; done) | sha256sum | cut -c1-32 > "$1/system/wydanie"
    chmod 0444 "$1/system/wydanie"
}
squashfs() { # $1 = katalog, $2 = plik wynikowy
    wydanie "$1"
    rm -f "$2"
    mksquashfs "$1" "$2" -quiet -no-progress -noappend -comp zstd -all-root -no-xattrs >/dev/null
    verity "$2" # Hash tree appended, root hash in $2.skrot
}

info "rdzen.squashfs"
przygotuj_rdzen "$C1_BUDOWA/rdzen" "$C1_WYNIK/sterowniki.skrot"
squashfs "$C1_BUDOWA/rdzen" "$C1_WYNIK/rdzen.squashfs"
cp "$C1_BUDOWA/rdzen/system/wydanie" "$C1_WYNIK/wydanie"

info "rdzen-test.squashfs (z programem testowym)"
przygotuj_rdzen "$C1_BUDOWA/rdzen-test" "$C1_WYNIK/sterowniki-test.skrot"
install -m 0555 "$C1_BUDOWA/bin/c1-test-systemu" "$C1_BUDOWA/rdzen-test/system/test-systemu"
install -m 0444 "$C1_BUDOWA/modul-bez-podpisu.ko" "$C1_BUDOWA/rdzen-test/system/modul-bez-podpisu.ko"
# Plik ze „#!” — test sprawdza, że jądro NIE uruchamia skryptów (brak CONFIG_BINFMT_SCRIPT).
printf '#!/rdzen/system/test-systemu --echo\n' > "$C1_BUDOWA/rdzen-test/system/skrypt-testowy"
chmod 0555 "$C1_BUDOWA/rdzen-test/system/skrypt-testowy"
obraz_strefy_probnej "$C1_BUDOWA/rdzen-test/strefy/probna.img"
warstwa_aplikacji_probnej "$C1_WYNIK/strefa-aplikacja-probna.img" 1 # 0.14.0 step 1b (its line: the catalog, step 2a)
warstwa_aplikacji_probnej "$C1_WYNIK/strefa-aplikacja-probna-2.img" 2 # step 2b: its update (the second catalog)
# 0.14.0 step 2a: the test server's catalog of the Sklep (scripts/test-sklep.sh) — made here, at the build, signed with the
# release key when the build has it (CI: the key is in the build's step only, and a C1 with the key takes nothing
# unsigned). Signed at the build's time, as the announcement. 0.25.0 (ADR 0094): format 2 — each entry "NR WERSJA MIN_C1
# ZGODNOSC LINIA": the test application for another base (9.9.9, image 2: C1 skips it), for this base (1.0.0) and zone 9
# (no such row: skipped); the second catalog (step 2b): its update 1.0.1. 0.28.7: LibreOffice too — the question before
# its installation ("Co ma otwierać …?"); the test's server has no image of it.
SKLEP_WYDANIE="$C1_BUDOWA/obj/wydanie"
ZGODNOSC="$C1_WYNIK/strefa-baza.zgodnosc"
INNA_ZGODNOSC="$C1_BUDOWA/inna-baza.zgodnosc"
printf '%064d\n' 0 | tr 0 f > "$INNA_ZGODNOSC"
LINIA_PROBNA="$C1_WYNIK/strefa-aplikacja-probna.img.linia"
"$SKLEP_WYDANIE" --galaz "$C1_GALAZ" sklep "$SOURCE_DATE_EPOCH" "$C1_WYNIK/sklep-test.bin" \
    6 9.9.9 0 "$INNA_ZGODNOSC" "$C1_WYNIK/strefa-aplikacja-probna-2.img.linia" 6 1.0.0 0 "$ZGODNOSC" "$LINIA_PROBNA" \
    8 1.0.0 0 "$ZGODNOSC" "$C1_WYNIK/c1-sklep-libreoffice.img.linia" 9 1.0.0 0 "$ZGODNOSC" "$LINIA_PROBNA" \
    >/dev/null || blad "katalog Sklepu dla testu"
"$SKLEP_WYDANIE" --galaz "$C1_GALAZ" sklep "$SOURCE_DATE_EPOCH" "$C1_WYNIK/sklep-test-2.bin" \
    6 1.0.1 0 "$ZGODNOSC" "$C1_WYNIK/strefa-aplikacja-probna-2.img.linia" \
    >/dev/null || blad "drugi katalog Sklepu dla testu (aktualizacja obrazu, krok 2b)"
# 0.22.0 step 8 (ADR 0090 Z1): signed test catalogs of both branches for scripts/test-powrot.sh (never released or packed)
for g in glowna beta; do
    "$SKLEP_WYDANIE" --galaz "$g" sklep "$SOURCE_DATE_EPOCH" "$C1_WYNIK/c1-sklep-$g-test.bin" \
        6 1.0.0 0 "$ZGODNOSC" "$LINIA_PROBNA" >/dev/null || blad "katalog Sklepu gałęzi $g dla testu"
done
# 0.14.0 step 3 (ADR 0070): the catalog of scripts/test-<obraz>.sh — the application's layer as zbuduj-strefe.sh builds it,
# at its version from strefy/sklep.txt (0.25.0); since 0.26.0 (ADR 0097) one for every application
python3 -I "$C1_REPO/scripts/wersje-aplikacji.py" | while read -r nr obraz wersja _; do
    "$SKLEP_WYDANIE" --galaz "$C1_GALAZ" sklep "$SOURCE_DATE_EPOCH" "$C1_WYNIK/sklep-test-$obraz.bin" \
        "$nr" "$wersja" 0 "$ZGODNOSC" "$C1_WYNIK/c1-sklep-$obraz.img.linia" >/dev/null || blad "katalog Sklepu dla testu: $obraz"
done || exit 1
squashfs "$C1_BUDOWA/rdzen-test" "$C1_WYNIK/rdzen-test.squashfs"

cp "$C1_REPO/jadro/cmdline" "$C1_WYNIK/cmdline"
(cd "$C1_WYNIK" && sha256sum bzImage initramfs.cpio rdzen.squashfs rdzen-test.squashfs rdzen.squashfs.skrot sterowniki.img sterowniki-test.img wydanie cmdline > SHA256SUMS)
{
    . "$C1_REPO/musl/wersja.env"
    echo "C1 $C1_WERSJA, jądro $C1_JADRO_WERSJA, musl $C1_MUSL_WERSJA + $(ls "$C1_REPO"/musl/latki | wc -l) łatki, fortify-headers 3.0.1, SOURCE_DATE_EPOCH=$SOURCE_DATE_EPOCH"
    dpkg-query -W -f '${Package} ${Version}\n' gcc-13 squashfs-tools 2>/dev/null || true
} > "$C1_WYNIK/srodowisko.txt"
info "gotowe:"; sed 's/^/    /' "$C1_WYNIK/SHA256SUMS"
