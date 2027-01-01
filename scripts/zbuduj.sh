#!/bin/sh
# Pełna budowa C1: jądro + biblioteka C (musl) + programy + obrazy + ISO + obraz USB (build/wynik/). Kolejne
# uruchomienia są przyrostowe.
. "$(dirname "$0")/wspolne.sh"
"$C1_REPO/scripts/zbuduj-jadro.sh"
"$C1_REPO/scripts/zbuduj-musl.sh"
"$C1_REPO/scripts/zbuduj-obraz.sh"
"$C1_REPO/scripts/zbuduj-c1efi.sh"
"$C1_REPO/scripts/zbuduj-iso.sh"
"$C1_REPO/scripts/zbuduj-usb.sh"
# 0.13.0 step 4 (ADR 0059): the same images with c1-test.efi (the log on the serial port) for the tests in QEMU
"$C1_REPO/scripts/zbuduj-iso.sh" --test
"$C1_REPO/scripts/zbuduj-usb.sh" --test
