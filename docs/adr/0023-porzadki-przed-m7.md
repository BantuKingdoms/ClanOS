# ADR 0023 — porządki w kodzie przed M7 (0.7.1)

**Status:** przyjęte (2026-11-08)

## Kontekst
Przed etapem M7 przejrzeliśmy cały kod jednym pytaniem: *czy te kawałki zmieniają się razem?* Wiele
rzeczy było zapisanych w kilku miejscach (lista aplikacji w 8 plikach, odczyt partycji C1-EFI w trzech,
kolory, ikona baterii, formatowanie liczb, pętle zapisu na dysk, mechanizm testów na hoście), co przy
każdej zmianie wymagało pamiętania o wszystkich kopiach.

## Decyzja
- Jedna lista usług i aplikacji: makra `C1_SYSTEM` / `C1_APLIKACJE` w `src/wspolne/c1_uslugi.h`;
  z niej nadzorca (usługi, profile klatek), pulpit, ekran, Zasoby, budowanie obrazu i testy.
- Kanały usług zadeklarowane w tabeli `kanaly[]` nadzorcy; start i koniec usługi bez wyjątków dla
  poszczególnych usług.
- Jeden czytnik partycji C1-EFI (`c1_efi.h`), pełny zapis/odczyt (`c1_io.h`), liczby little-endian
  (`c1_bajty.h`), wersja jako tekst (`c1_wersja_tekst`).
- W przyborniku: liczby (`c1_liczba.h`), przyciski, pole tekstowe, ikona baterii; paleta C1 w
  `c1_grafika.h`.
- Wspólne kroki skryptów w `scripts/wspolne.sh` (`make_jadra`, `grub_poczatek`), jedna reguła fuzzingu,
  wspólny mechanizm testów na hoście (`testy/host/c1_test_host.h`) i w QEMU (`testy/qemu/c1qemu.py`).
- Nowa aplikacja Kalkulator jako pierwsza dodana według nowego przepisu (skill `clan-dev`).

## Konsekwencje
Typowa zmiana (nowa aplikacja, nowy kolor, format partycji) jest w jednym miejscu. Zachowanie systemu
bez zmian, potwierdzone pełnym `scripts/testy.sh`. Dalsze przeglądy (pomocnicy szukający pozostałych
powtórzeń) przerwane na prośbę właściciela — lista do dokończenia przed M7 była w `docs/PRZED-M7.md`.

**Dokończone w 0.7.3** (2026-11-09): testy w QEMU bez stałych pauz, testy na hoście sprawdzają zachowanie,
ostatnie przejrzenie kodu (system, interfejs, skrypty i testy). Plik `docs/PRZED-M7.md` usunięty.
