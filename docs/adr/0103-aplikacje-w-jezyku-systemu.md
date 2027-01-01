# 0103. Aplikacje stref w języku i motywie systemu

- Status: Przyjęty; wdrożony w 0.28.0
- Data: 2026-12-22
- Dotyczy: ADR 0100 (języki), ADR 0043 (przeglądarka), ADR 0064, 0070 i 0094 (Sklep, własne wersje aplikacji), ADR 0090 pkt 3

## Kontekst
Właściciel chce, żeby Firefox i aplikacje ze Sklepu mówiły językiem systemu, a dla aplikacji, które mają osobne wersje językowe, C1
pobierał właściwą. Aplikacje mają już własne wydania (ADR 0094): podpisany katalog mówi, jaki obraz jest najnowszy, a C1 pobiera go
w tle. W trakcie prac właściciel dodał: Firefox ma sam wziąć motyw C1, jasny albo ciemny. Starsze C1 czytają katalog formatu 2 i odrzucają w nim wszystko, czego nie znają.

## Decyzja
1. **Strefa dostaje język przy starcie sesji** (`c1.jezyk=pl|en` na linii poleceń jądra strefy). Zmiana języka w Ustawieniach
   działa w sesji od jej następnego otwarcia.
2. **Firefox ma oba języki w obrazie** (angielski wbudowany, polski z pakietu) — program startowy strefy wpisuje język do profilu.
   Nie potrzeba osobnych obrazów przeglądarki.
3. **Aplikacje Chromium i GTK** dostają język w `LANGUAGE` i `--lang`. Discord ma wszystkie języki w sobie: ekran logowania jest
   w języku systemu, a po zalogowaniu rządzi ustawienie konta.
4. **Foldery sesji** („Pobrane”, „Z C1”) mają nazwę w języku systemu („Downloads”, „From C1”); przy zmianie języka program startowy
   zmienia nazwę istniejącego folderu, więc pliki zostają.
5. **Aplikacja z osobnymi wersjami językowymi** ma dwie tabele pakietów: `strefy/<obraz>.txt` (polska) i `strefy/<obraz>-en.txt`
   (angielska), jeden numer wersji i dwie warstwy. Aplikacja bez drugiej tabeli jest jedna dla wszystkich — nikt nie pobiera
   dwa razy tego samego.
6. **Katalog na język:** `c1-sklep2.bin` jest polski i domyślny, `c1-sklep2-en.bin` (Beta: `c1-sklep2-beta-en.bin`) — angielski, w tym
   samym formacie i z tym samym podpisem. C1 czyta katalog swojego języka; dalsza droga (porównanie obrazu, pobranie w tle, próba
   i powrót) nie wie o językach. Zmiana języka to po prostu inny katalog, więc inny obraz aplikacji przychodzi jak aktualizacja.
   Odrzucone: pole języka we wpisie — starsze C1 odrzuciłyby cały katalog, więc i tak potrzebny byłby drugi plik i drugi format.
7. **Gdy katalogu języka nie ma albo jest za stary, C1 bierze domyślny.** Aplikacja w innym języku jest lepsza niż żadna. Przyjęty
   katalog języka C1 trzyma do 24 godzin mimo nieudanych pytań — inaczej jedna przerwa w sieci zmieniałaby wersję tam i z powrotem.
8. **Motyw idzie do strefy od razu**, także przy otwartym oknie: ekran mówi go VMM-owi, VMM strefie, a program startowy strefy
   zapisuje ustawienie GTK w pliku, na który patrzy GLib (`GSETTINGS_BACKEND=keyfile`). Firefox rysuje się w tych kolorach i mówi je
   stronom. Potrzebny jest tylko mały schemat ustawień i plik stylu, który włącza ciemny wariant Adwaity z samego GTK.
   Oba są w warstwie przeglądarki, nie w obrazie bazowym: Chromium czyta z tego samego schematu inne klucze bez pytania, czy są,
   i Discord kończył się przy starcie. Aplikacje ze Sklepu zostają przy własnym wyborze motywu.
   Odrzucone: ustawienie w profilu Firefoksa — czyta je tylko przy starcie; portal D-Bus — nowy proces i nowa powierzchnia ataku.

## Konsekwencje
- Dziś żadna aplikacja nie potrzebuje dwóch warstw: angielski katalog ma te same wpisy co polski. Drogę dwóch warstw sprawdzają
  testy na hoście (aplikacja „edytor” z przepisu) i `test-sklep.sh`.
- Workflow „Sklep — aplikacje” odświeża katalog Bety raz dziennie dopiero, gdy trafi do Głównej; do tego czasu robi to każde
  wypchnięcie na `beta`, a w przerwie działa punkt 7.
- Drzwi w jedną stronę: brak. Starsze C1 czytają dalej swój katalog, a obrazy w skarbcu są takie same.
