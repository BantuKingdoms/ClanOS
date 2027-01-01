# Komunikaty stref

Komunikaty między VMM-em strefy a resztą C1 oraz te, które mówią o strefach. Każdy to 32 bajty (`c1_komunikat.h`), sprawdzane
pole po polu przez odbiorcę (`src/wspolne/c1_kom_strefa.c` i sąsiednie pliki kanałów; `test_komunikat`, `fuzz_komunikat`).
Kanały VMM-a: fd 3 — ekran, fd 7 — nadzorca, fd 8 — skarbiec. Bufory karty (`STREFA_BUFOR`, `STREFA_OBRAZ`) i widoczność
okna (`WIDOCZNOSC`) opisuje [`ekran.md`](ekran.md), pośrednika grafiki (`POSR_*`) — [`posrednik.md`](posrednik.md), dekodera filmów
(`FILMY_*`) — [`filmy.md`](filmy.md), łącznika (`LACZNIK_*`) — [`lacznik.md`](lacznik.md).

## Okno i ekran
| Komunikat | Kierunek | Pola |
|---|---|---|
| `KLIENT` (rola `STREFA`) | nadzorca → ekran | `b` = numer strefy (1…`C1_STREFY_MAKS`) |
| `OKNO` | ekran → gui | okno strefy: `a` = 0, `c` = numer strefy |
| `ROZMIAR` | ekran → VMM (fd 3) | obiekt = okno, a, b = nowy rozmiar obrazu (od 640 × 480), c = `C1_ROZMIAR_*` (0 zwykłe, 1 zmaksymalizowane, 2 pełny ekran); odpowiedź: `POWIERZCHNIA` e = 1 tego rozmiaru (`ekran.md`) |
| `PELNY_EKRAN` | VMM → ekran (fd 3) | obiekt = okno, a = 1 gość prosi o pełny ekran / 0 wyszedł z niego; tylko zmiany, najwyżej 4 na sekundę (`ekran.md`) |
| `UPUSC_STREFA` | ekran → VMM (fd 3) | obiekt = okno, a, b = punkt w obrazie, c = liczba plików 1…8, reszta 0 — upuszczono pliki na okno; VMM: ramka `UPUSC` dla agenta (`ekran.md`) |
| `SCHOWEK` | ekran → VMM (fd 3, + memfd) | obiekt = okno, a = bajty tekstu, b = skąd (0 C1, numer strefy) — tuż przed Ctrl+V do okna (`ekran.md`) |
| `SCHOWEK_USTAW` | VMM → ekran (fd 3, + memfd) | obiekt = okno, a = bajty — tekst skopiowany w strefie (ekran bierze go tylko po geście w oknie) |

## Uruchamianie, stan i sesje
| Komunikat | Kierunek | Pola |
|---|---|---|
| `URUCHOM_STREFE` | gui → nadzorca (fd 4); program testowy → nadzorca | `a` strefa 1…`C1_STREFY_MAKS`, `b` tryb gościa testowego 0…`C1_STREFA_TRYB_MAKS` (≠ 0 tylko od programu testowego; tryby — `strefa-srodek.md`, „Gość próbny”), `c` (tylko program testowy, aplikacja ze Sklepu, `b` = 0): 0 — uruchom, `C1_STREFA_INSTALUJ` / `C1_STREFA_USUN` — zainstaluj / usuń jej obraz (`TEST_WYNIK` po końcu zadania), reszta 0; prośba o strefę, która zamyka się w tle: nadzorca otwiera ją sam, gdy stara maszyna skończy |
| `STREFA_STAN` | nadzorca → gui (fd 5) | `a` strefa, `b` powód 1…`C1_STREFA_STAN_MAKS`: nie ruszyła — `C1_STREFA_BEZ_WIRTUALIZACJI`, `_ZA_MALO_PAMIECI`, `_BRAK_OBRAZU` (aplikacja ze Sklepu: nie jest zainstalowana); zamknęła się sama — `C1_STREFA_KONIEC_PAMIEC` (pamięć strefy), `_LIMIT` (zużyła całą pamięć, którą C1 jej daje), `_PAMIEC_C1` (pamięć komputera), `_AWARIA`, `_BLAD`, `_OBRAZ` (obraz ze Sklepu niezgodny z drzewem, usunięty); reszta 0 |
| `STREFY_STAN` | nadzorca → gui (fd 5), Ustawienia (fd 4), ekran (kanał sterujący) | `a` bity stref, które pamiętają (bit nr−1), `b` = 1 komputer ma wirtualizację, `c` = 1 dane C1 na dysku (bez tego `a` = 0), `d` bity stref, które działają, `e` bity stref, które **zamykają się** w tle (tylko działające: `e` ⊆ `d`) |
| `STREFA_ZAMYKA` | VMM → nadzorca (fd 7) | obiekt 0, reszta 0 — użytkownik zamknął strefę: okna już nie ma, maszyna kończy się w tle |
| `STREFA_ZAMKNIJ` | nadzorca → VMM (fd 7) | obiekt = strefa, reszta 0 — zamknij się jak po „zamknij” na pasku (C1 się wyłącza albo uruchamia ponownie: nadzorca czeka na strefy) |
| `STREFA_POBUDKA` | nadzorca → VMM (fd 7) | obiekt 0, `a` = ile sekund komputer spał, reszta 0 — zegar gościa stał: VMM mówi agentowi, która jest godzina (ADR 0109) |
| `STREFA_KLUCZ` | nadzorca → VMM (fd 7) | obiekt 0, `a` = 1: skarbiec zaraz wymaże klucz (sen z hasłem) — VMM zapisuje dysk strefy i od tej chwili czeka na odpowiedzi skarbca bez limitu; 0: klucz wrócił; reszta 0 (ADR 0121) |
| `STREFA_ZEGAR` | nadzorca → VMM (fd 7) | obiekt 0, reszta 0 — zegar C1 został właśnie ustawiony z internetu: VMM mówi agentowi, która jest godzina, tak samo jak po `STREFA_POBUDKA` |
| `STREFA_NAZWA` | nadzorca → gui, Ustawienia, ekran; Ustawienia → nadzorca (nowa nazwa) | obiekt = strefa, `a`…`e` = nazwa sesji, 20 bajtów UTF-8 dopełnione zerami (`c1_strefa_nazwa_dobra`: bez znaków sterujących, niewidocznych i zmieniających kierunek, bez spacji na brzegach); nigdy w logu |
| `STREFA_TRWALOSC` | Ustawienia → nadzorca | obiekt = strefa, `a` = `C1_STALA` / `C1_JEDNORAZOWA` (od następnego otwarcia), reszta 0 |
| `STREFA_WYCZYSC` | Ustawienia → nadzorca; program testowy → nadzorca | obiekt = strefa, reszta 0 — „Wyczyść dane sesji” |
| `STREFA_WYCZYSZCZONO` | nadzorca → Ustawienia | obiekt = strefa, `a` = `C1_STREFA_WYCZ_OK` / `_DZIALA` (otwarta — najpierw zamknij) / `_BLAD`, `b` = usunięte kawałki, reszta 0 |
| `STREFA_OBRAZ_W_OKNIE` | VMM → nadzorca (fd 7) | obiekt 0, reszta 0 — raz: pierwszy obraz gościa jest w oknie (`okno.c`); dla aplikacji ze Sklepu, która wystartowała z **nowym obrazem**, nadzorca uznaje go wtedy za dobry (`sklep_obrazy.c`, ADR 0066 pkt 6) |

## Sieć i dźwięk
| Komunikat | Kierunek | Pola |
|---|---|---|
| `STREFA_POLACZ` | VMM → nadzorca (fd 7) | połączenia — obiekt = połączenie 1…128: TCP: a = adres IPv4 (`c1_siec_serwer_dobry`), b = port 1…65535, c = `C1_STREFA_TCP`; bajty pobrane przez strefę pobierania: a = b = 0, c = `C1_STREFA_POBRANE`; przepływ UDP: obiekt = 1…`C1_STREFA_UDP_MAKS` (32), a = adres IPv4, b = port, c = `C1_STREFA_UDP`; dla całej strefy — obiekt = a = b = 0: c = `C1_STREFA_DNS` (gniazdo do serwera DNS), `C1_STREFA_FILMY` (dekoder filmów), `C1_STREFA_LACZNIK` (łącznik, ADR 0124); d = e = 0 |
| `STREFA_GNIAZDO` | nadzorca → VMM (+ 1 deskryptor) | obiekt jak w prośbie, a = o co prosił VMM (c prośby): gniazdo TCP w trakcie łączenia, gniazdo UDP do serwera DNS (port 53) albo z adresem przepływu, koniec pary do programu zapisującego, kanał do dekodera filmów albo łącznika strefy; reszta 0 |
| `STREFA_ODMOWA` | nadzorca → VMM | obiekt jak w prośbie, a = `C1_STREFA_ODM_*` (adres poza D3, brak sieci albo DNS, limit, błąd, `ZGODA` — wiersz strefy nie daje jej sieci), b = o co prosił VMM (c prośby), reszta 0; `LIMIT` przy procesie strefy: poprzedni jeszcze się kończy — VMM pyta znowu |
| `DZWIEK_KANAL` | nadzorca → VMM (fd 7, + 1 deskryptor) | wszystko 0 — kanał do usługi dźwięku (klient `STREFA` z numerem strefy; od nowa po restarcie usługi); tylko strefy z oknem (`dzwiek.md`) |

## Pamięć
| Komunikat | Kierunek | Pola |
|---|---|---|
| `STREFA_PAMIEC` | VMM → nadzorca, najwyżej raz na sekundę | obiekt 0, a = pamięć gościa trzymana w C1 (MiB — strony memfd), b = dostępna w gościu wg jego statystyk (−1: jeszcze brak; podpowiedź), c = w balonie, d = cel balonu, e = oddane C1 od startu (a–d: 0…`C1_STREFA_PAMIEC_MAKS`, e: 0…`INT32_MAX`) |
| `STREFA_BALON` | nadzorca → VMM; program testowy → nadzorca | obiekt = strefa, a = cel balonu 0…`C1_STREFA_PAMIEC_MAKS` MiB, reszta 0; cel ustawia rozdzielacz nadzorcy (`nadzorca.md`); strefa programu testowego (tryby 1…9) — tylko jego prośby |
| `STREFA_FOKUS` | gui → nadzorca (fd 4) | obiekt 0, a = strefa, której okno ma fokus 0…`C1_STREFY_MAKS` (0: żadna), reszta 0; tylko od gui (UID), podpowiedź dla rozdzielacza i `oom_score_adj` |
| `STREFA_PRZYDZIAL` | nadzorca → Zasoby (fd 4, co sekundę), gui (fd 5, tuż przed `MALO_PAMIECI`) | obiekt = działająca strefa, a = ile używa (pamięć gościa w C1), b = ile może dostać (górna granica minus cel balonu), MiB 0…`C1_STREFA_PAMIEC_MAKS`; c = 1 jej okno ma fokus; d = e = 0 |
| `MALO_PAMIECI` | nadzorca → gui (fd 5) | obiekt 0, a = ile C1 ma wolnej pamięci (MiB, 0…`C1_PAMIEC_MAKS_MIB`), b = bit nr−1: strefa nr w okienku (tylko bity stref, nie 0), reszta 0 |

## Szybka grafika
| Komunikat | Kierunek | Pola |
|---|---|---|
| `STREFY_GRAFIKA` | nadzorca → gui (fd 5), Ustawienia (fd 4), Zasoby, ekran (kanał sterujący), po `STREFY_STAN` | `a` bity sesji z włączonym przełącznikiem „Szybka grafika”, `b` bity stref, które działają teraz ze swoim pośrednikiem grafiki (znak na ramce), reszta 0 |
| `STREFA_GRAFIKA` | Ustawienia → nadzorca | obiekt = strefa, `a` = 1 włącz / 0 wyłącz (od następnego otwarcia), reszta 0 |
| `STREFA_PROCESOR` | VMM → nadzorca (fd 7); nadzorca → gui (fd 5) | sesja z włączoną szybką grafiką i tak rysuje procesorem (reguła `rysowanie.c`: dwa pomiary kompozytora strefy pod rząd — co najmniej 20 obrazów okien z pamięci w 10 s i mniej niż ćwierć tego z karty; raz w życiu strefy). Od VMM: obiekt 0, a = powód `C1_STREFA_PROC_*` (1 `POSREDNIK` — pośrednik grafiki się zakończył, 2 `BEZ_KARTY` — program w strefie nie otworzył kontekstu karty, 3 `ZAMKNELA` — zamknął wszystkie, np. przeglądarka po błędzie karty, 4 `MIMO_KARTY` — ma kontekst, a obraz wypełnia sam, 5 `BEZ_MOSTU` — pośrednik nie dał mostu przy starcie), b = obrazy z karty, c = z pamięci (ostatnie 10 s), d = konteksty karty gościa teraz, e = od startu (`d` ≤ `e`; liczby 0…`C1_STREFA_PROC_LICZBA_MAKS`). Do gui: obiekt 0, a = strefa, b = powód, c, d = obrazy z karty i z pamięci, e = 0 — okienko „<nazwa> rysuje procesorem” z kodem powodu; nadzorca przekazuje je raz w życiu strefy, tylko strefy z oknem i nie powód 5 na komputerze, którego karta nie ma szybkiej grafiki wcale (`strefa_procesor_okienko()` — tam to nie awaria, zostaje wpis w logu) |
| `STREFA_KARTA` | VMM → nadzorca (fd 7); nadzorca → Zasoby (fd 4) | czym naprawdę rysuje sesja z włączoną szybką grafiką — po każdym pomiarze kompozytora strefy (co 10 s, tylko gdy okno się zmienia). Od VMM: obiekt 0, a = zgłoszenia rysowania wysłane do karty od poprzedniego pomiaru (`POSR_WYNIK` d), b = zgłoszenia filmów (`POSR_WYNIK` e — VCN karty AMD — plus klatki dekodera filmów Intela, `filmy_lacze.c`), c, d = obrazy okna z karty i z pamięci w tym pomiarze, e = bity `C1_STREFA_KARTA_FL_MOST` (urządzenie ma most do pośrednika) i `_PADL` (pośrednik się zakończył); liczby 0…`C1_STREFA_PROC_LICZBA_MAKS`. Do Zasobów, co sekundę przed `ZASOBY_KARTA`, dla każdej strefy z oknem, której VMM działa, a sesja ma szybką grafikę: obiekt = strefa, a…d jak wyżej (ostatni pomiar), e = te bity i `C1_STREFA_KARTA_FL_STARE` (pomiaru nie było od 25 s albo jeszcze nie przyszedł). Nadzorca (`karta_pomiar.c`) pisze do logu każdą zmianę rodzaju („strefa N: szybka grafika — rysuje kartą / procesorem / nic (okno stoi)” z liczbami) — trafia do raportu na pendrive |

## Pliki ze strefy do C1
| Komunikat | Kierunek | Pola |
|---|---|---|
| `STREFA_PLIK` | VMM → nadzorca (fd 7, + memfd) | obiekt = numer pliku u VMM 1…`C1_PS_NR_MAKS`, a, b = rozmiar (niskie, wysokie; 0…`C1_PS_ROZMIAR_MAKS`), c = długość nazwy 1…127, d = numer pliku C1, którego to zmieniona wersja (0: nowy plik), e = 0; memfd zapieczętowany, dokładnie c bajtów — nazwa C1 (VMM naprawił ją `c1_dok_nazwa_popraw`, nadzorca sprawdza `c1_dok_nazwa_poprawna`) |
| `STREFA_PLIK_KAWALEK` | VMM → nadzorca (fd 7, + memfd) | obiekt = plik, a = bajty 1…`C1_DOK_KAWALEK` (każdy kawałek prócz ostatniego: cały), b = numer kawałka 0…4095, c = 1 ostatni / 0, d = e = 0; tylko po `C1_PLIK_WYSLIJ`, następny dopiero po `C1_PLIK_DALEJ` |
| `STREFA_PLIK_KONIEC` | VMM → nadzorca (fd 7) | obiekt = plik, a = `C1_PS_W_BLAD` (strefa złamała zasady portu plików — połączenie zamknięte) albo `C1_PS_W_ZOSTAWIONY` (strefa go wycofała: zniknął, zmienił się, agent odszedł), reszta 0 |
| `STREFA_PLIK_ODP` | nadzorca → VMM (fd 7) | obiekt = plik, a = `C1_PLIK_WYSLIJ` (przyszła jego kolej na zapis) / `C1_PLIK_DALEJ` (skarbiec ma kawałek) / `C1_PLIK_GOTOWE` (koniec: b = `C1_PS_W_*` — zapisany, zostaje, za mało miejsca, za duży, błąd, odmowa), b poza `GOTOWE` 0, reszta 0 |
| `POBRANIE` | nadzorca → gui (fd 5, + memfd) | obiekt = strefa, a = plik, b, c = rozmiar, d = długość nazwy 1…127, e = `C1_POB_ROD_*` (ADR 0104): `PYTAJ` — okienko „<sesja> pobrała plik”, `OD_RAZU` — zapis bez pytania po geście w oknie strefy, `ZMIANA` — nadzorca zapisuje już w oryginale; memfd jak w `STREFA_PLIK` (gui czyta i sprawdza nazwę jeszcze raz) |
| `POBRANIE_DECYZJA` | gui → nadzorca (fd 4); program testowy → nadzorca | obiekt = strefa, a = plik, b = 1 „Zapisz w Pobranych” (także pliku zostawionego wcześniej, z panelu „Pliki w tym oknie”) / 0 „Zostaw…” (albo „OK” pliku za dużego), reszta 0 |
| `POBRANIE_WYNIK` | nadzorca → gui (fd 5) | obiekt = strefa, a = plik, b = `C1_PS_W_*`; zapisany: c = `C1_POB_GDZIE_*` (Pobrane, oryginał, obok), d = jego numer w Plikach, e = typ 1…`C1_TYPY_MAKS`, inaczej 0 — jego okienko znika; bez zapisu gui mówi dlaczego |

## Pliki z C1 do strefy
| Komunikat | Kierunek | Pola |
|---|---|---|
| `DOK_DO_STREFY` | Pliki, pulpit → skarbiec | obiekt = widoczny plik, a = strefa z oknem, b = tryb `C1_PS_TRYB_*`: 1 „Otwórz za pomocą” sesja (nowa karta) / 0 „Wyślij do” / 2 upuszczony na okno / 3 wybrany w oknie „Otwórz” programu, reszta 0; tylko z prawem `P_STREFA` (Pliki, pulpit — pliki Pulpitu) — odpowiedź `DOK_WYNIK` |
| `SKARB_DO_STREFY` | skarbiec → nadzorca (kanał sterujący, + memfd) | obiekt = plik, a = strefa, b = tryb (0…3; też 4 — plik, który „Zapisz jako” programu ma zastąpić), reszta 0; memfd: wpis pliku (`C1_DOK_WPIS_BAJTY`) — kanał nadzorcy `C1_WL_DO_STREF` może go teraz czytać |
| `STREFA_DO_PLIK` | nadzorca → VMM (fd 7, + memfd) | obiekt = numer pliku u C1 1…`C1_PS_NR_MAKS`, a, b = rozmiar (≤ `C1_DOK_MAKS_BAJTY`), c = długość nazwy 1…127, d = tryb 0…3 (wyślij, otwórz, upuść, okno programu), e = 0; memfd z nazwą |
| `STREFA_DO_KAWALEK` | nadzorca → VMM (fd 7, + memfd) | obiekt = plik, a = bajty 1…`C1_DOK_KAWALEK`, b = numer kawałka, reszta 0 — tylko po `STREFA_DO_ODP` DALEJ |
| `STREFA_DO_ODP` | VMM → nadzorca (fd 7) | obiekt = plik, a = `C1_PLIK_DALEJ` (następny kawałek) / `C1_PLIK_GOTOWE` (b = 0 w „Z C1” sesji, 1 nie), reszta 0 |

## Okno plików C1 dla programu w strefie (ADR 0105)
Jedna prośba naraz na strefę. Wybrany plik idzie zwykłą drogą „Pliki z C1 do strefy”, w trybie 3.

| Komunikat | Kierunek | Pola |
|---|---|---|
| `STREFA_OKNO` | VMM → nadzorca (fd 7, + memfd, gdy b > 0) | obiekt = prośba strefy 1…`C1_PS_NR_MAKS`, a = `C1_OKNO_OTWORZ` / `C1_OKNO_ZAPISZ`, b = długość nazwy, pod którą program chce zapisać (przy „Otwórz” 0), reszta 0; memfd: ta nazwa |
| `OKNO_PLIKOW` | nadzorca → gui (fd 5, + memfd jak wyżej) | obiekt = strefa, a, b jak `STREFA_OKNO` — gui pokazuje okno tylko po świeżym geście użytkownika w tym oknie |
| `STREFA_POKAZ` | nadzorca → gui (fd 5) | obiekt = strefa, reszta 0 — użytkownik otworzył plik w działającej strefie: jej okno wychodzi na wierzch |
| `OKNO_PLIKOW_ODP` | gui → nadzorca (fd 4) | obiekt = strefa, a = `C1_OKNO_ANULOWANE` albo `C1_OKNO_ODMOWA`, reszta 0 (wybór użytkownika przychodzi od skarbca) |
| `SKARB_ZAPIS_STREFY` | skarbiec → nadzorca (kanał sterujący, + memfd) | obiekt = folder, a = strefa, b = długość nazwy 1…127, reszta 0; memfd: nazwa — kanał nadzorcy `C1_WL_DO_STREF` może teraz założyć tam plik |
| `STREFA_OKNO_ODP` | nadzorca → VMM (fd 7, + memfd, gdy miejsce) | obiekt = prośba, a = `C1_OKNO_ANULOWANE` / `C1_OKNO_ODMOWA` (b = c = 0) albo `C1_OKNO_MIEJSCE`: b = numer pliku u C1 (jak `STREFA_DO_PLIK`), c = długość nazwy, reszta 0; memfd: nazwa |

## Powiadomienia programów strefy (ADR 0128)
Treść jedzie zawsze w zapieczętowanym memfd: tytuł, bajt zerowy, tekst (`src/wspolne/c1_powiad.h`). Każdy odbiorca sprawdza ją od nowa. Numer
nadaje agent strefy, 1…`C1_PS_NR_MAKS`.

| Komunikat | Kierunek | Pola |
|---|---|---|
| `STREFA_POWIAD` | VMM → nadzorca (fd 7, + memfd, gdy a > 0) | obiekt = numer powiadomienia, a = bajty tekstu `C1_POWIAD_MIN`…`C1_POWIAD_MAKS` albo 0 (program je wycofał), reszta 0 |
| `POWIADOMIENIE` | nadzorca → gui (fd 5, + memfd jak wyżej) | obiekt = strefa, a = numer, b = bajty tekstu albo 0 (wycofane), reszta 0 — po zgodzie z wiersza strefy, sprawdzeniu tekstu i limicie |
| `POWIADOMIENIE_ODP` | gui → nadzorca (fd 4) | obiekt = strefa, a = numer, b = `C1_POWIAD_ZAMKNIETE` / `C1_POWIAD_KLIK`, reszta 0 |
| `STREFA_POWIAD_ODP` | nadzorca → VMM (fd 7) | obiekt = numer, a = `C1_POWIAD_ZAMKNIETE` / `C1_POWIAD_KLIK`, reszta 0 — także od razu, gdy C1 go nie bierze |

## Dysk sesji w skarbcu
| Komunikat | Kierunek | Pola |
|---|---|---|
| `SKARB_CZYTAJ`, `SKARB_ZAPISZ`, `SKARB_USUN`, `SKARB_DANE`, `SKARB_WYNIK` (dysk strefy) | VMM ↔ skarbiec (fd 8) | obiekt = `C1_OB_DYSK` + kawałek (0…65 535), zapis i dane — najwyżej 64 KiB; VMM wysyła do 16 zapisów naraz, a skarbiec zatwierdza razem te, które zastał w kanale (`skarbiec.md`); brak kawałka: `WYNIK` b = `C1_SKARB_BRAK` (VMM czyta wtedy pusty dysk) |
| `SKARB_WYCZYSC` | nadzorca → skarbiec (kanał sterujący) | `a` = właściciel — profil strefy (inny — odrzucony), reszta 0 |
| `SKARB_WYCZYSZCZONO` | skarbiec → nadzorca | `a` = ten właściciel, `b` = 0 albo `C1_MAG_*`, `c` = usunięte kawałki, reszta 0 |
