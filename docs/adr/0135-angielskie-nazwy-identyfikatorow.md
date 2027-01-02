# 0135. Angielskie nazwy plików i identyfikatorów w kodzie

- Status: Przyjęty
- Data: 2027-01-01
- Dotyczy: ADR 0100 (uzupełnienie), ADR 0095 (dokumenty), migracja nazw źródeł

## Kontekst
ADR 0100 ustala, że teksty użytkownika pozostają polskimi napisami w kodzie, a ich angielskie odpowiedniki są w katalogach językowych. Osobne żądanie dotyczy nazw plików i identyfikatorów w kodzie. Dotychczasowa reguła „nazwy w kodzie po polsku” nie może być zmieniana globalnym podstawieniem: nazwy mają różne znaczenia w zależności od zakresu, a część z nich jest częścią protokołu albo zapisanych danych.

## Decyzja
1. Reguły `T`/`TS`/`TK`, katalogów `languages/`, wyboru języka i zapisu w `grubenv` nie zmieniają się. Polskie napisy użytkownika i ich angielskie pary pozostają obowiązkowe. Nie wykonujemy masowego tłumaczenia komentarzy, dokumentacji, changelogów ani tekstów interfejsu.
2. Migracja obejmuje pierwotne pliki C/H i ich nazwy oraz identyfikatory w całym repozytorium, z odwołaniami w kodzie, testach, skryptach budowy i dokumentach wskazujących ścieżki. Nazwy mają być angielskie domyślnie; nazwy pochodzące z języków Bantu są dopuszczalne tylko po dodaniu ich znaczenia do słownika. Jedno pojęcie ma jedną nazwę.
3. Migracja obejmuje także nazwy runtime i identyfikatory zapisywane w danych, jeśli są częścią kontraktu. Zmiana takiej nazwy wymaga audytu i ścieżki zgodności dla starej wartości (aliasa, czytnika albo migracji). Nie wolno cicho złamać istniejących zapisów ani protokołów.
4. Wartości liczbowe protokołu, numery usług/aplikacji/stref, rozmiary komunikatów i układy struktur pozostają niezmienione. Każda rodzina migracji zawiera audyt wire i persisted: wartości, kolejność pól, rozmiary i offsety muszą pozostać identyczne.
5. Migracja odbywa się rodzinami, jedna na raz, z mapą nazw, audytem referencji i testami. Nie stosujemy globalnego podstawienia leksykalnego. Deklaracje, referencje, makra z token-pasting i kolizje nazw są sprawdzane osobno; nazwy wygenerowane przez makra nie są edytowane w miejscach ekspansji.
6. Nie obejmujemy migracją trzeciego kodu, `src/zewnetrzne/`, `musl/`, łatek jądra ani wygenerowanych artefaktów. Odwołania do zmienionych ścieżek pierwotnych plików aktualizujemy bez tłumaczenia reszty dokumentacji.

## Rodzina 1: bajty (2027-01-01)

Pierwsza rodzina obejmuje wyłącznie nagłówek `src/wspolne/c1_bajty.h`, przemianowany na `src/wspolne/c1_bytes.h`, oraz jego referencje. Zmiana identyfikatora ochrony nagłówka to `C1_BAJTY_H` → `C1_BYTES_H`. Zatwierdzone odpowiedniki funkcji są następujące:

| Dawna nazwa | Nowa nazwa |
|---|---|
| `c1_c_le` | `c1_read_le` |
| `c1_z_le` | `c1_write_le` |
| `c1_c16`, `c1_c32`, `c1_c64` | `c1_read16`, `c1_read32`, `c1_read64` |
| `c1_c32be` | `c1_read32be` |
| `c1_z16`, `c1_z32`, `c1_z64` | `c1_write16`, `c1_write32`, `c1_write64` |
| `c1_same_zera` | `c1_all_zero` |

Rodzina obejmuje 71 plików pierwotnych, testów i żywej dokumentacji ścieżek. Funkcje pozostają `static inline`; nie zmieniono żadnych wartości liczbowych, offsetów, układów struktur, kluczy zapisanych ani napisów protokołu. Nie ma zatem zmiany ABI ani kontraktu danych. Historyczne wpisy w `CHANGELOG.md` i starszych ADR-ach pozostają bez zmian.

Walidacja rodziny obejmuje samodzielny test bajtów oraz testy `test_manifest`, `test_wolumin`, `test_efi_wpis`, `test_sesje`, `test_tpm`, `test_pliki_strefy`, `test_rozmieszczenie`, `test_strefa_czasu` i `test_komunikat`. Testy wymagające dodatkowych narzędzi środowiska (`grub-editenv`, `sfdisk`, `mformat`, `pkg-config`/FreeType) nie były dostępne; ich nieudane uruchomienie nie jest traktowane jako walidacja migracji.

## Konsekwencje
Kod i nazwy zewnętrznych identyfikatorów stają się spójne, ale zachowanie systemu i stare zapisy pozostają kompatybilne. Dokumentacja żywa wskazuje nowe ścieżki; historyczne ADR-y i `CHANGELOG.md` pozostają bez przepisywania dawnych nazw. Każda rodzina jest odwracalna bez utraty danych.

## Rozważane alternatywy
Zmiana tylko ścieżek pozostawiałaby mieszany interfejs C; globalne podstawienie wszystkich identyfikatorów naruszałoby znaczenia i kontrakty. Dlatego wybrano rodziny z mapą, audytem referencji i testami zgodności.
