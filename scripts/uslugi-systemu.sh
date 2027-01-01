#!/bin/sh
# Usługi systemu C1: nazwy programów z C1_SYSTEM (src/wspolne/c1_uslugi.h — jedyna lista), po jednej w wierszu.
# Używają: Makefile (programy do zbudowania), scripts/zbuduj-obraz.sh (pliki w /rdzen/system).
# Wiersz, którego skrypt nie rozumie, to błąd (kod 1), nigdy program pominięty po cichu w obrazie.
exec awk '
    /^#define C1_SYSTEM\(X\)/ { w = 1; next }
    w && /^$/ { w = 0 }
    w && /^    X\(/ {
        if (match($0, /^    X\([A-Z_0-9]+, *[A-Z_0-9]+, *[0-9]+, *"[a-z_0-9]+"/)) {
            split(substr($0, RSTART, RLENGTH), pola, "\"")
            print pola[2]
            n++
        } else {
            print "uslugi-systemu.sh: niezrozumiały wiersz C1_SYSTEM: " $0 > "/dev/stderr"
            zle = 1
        }
    }
    END { exit (zle || !n) ? 1 : 0 }
' "$(dirname "$0")/../src/wspolne/c1_uslugi.h"
