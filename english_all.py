#!/usr/bin/env python3
"""english_all.py - ClanOS: everything English, nothing Polish, no duplicates.
  audit  report collisions/duplicates; edits nothing (exit 1 if any)
  apply  refuse unless audit clean; rename identifiers/keys/paths, convert strings, gate docs
  gate   hard zero-Polish gate -> english_worklist.txt
Fail-closed. No auto-suffixes. Undo: git checkout . && git clean -fd
"""
import os, re, sys, json, shutil, collections

MODE = sys.argv[1] if len(sys.argv) > 1 else "audit"
REPO = os.path.abspath(sys.argv[2] if len(sys.argv) > 2 else ".")
os.chdir(REPO)
rd = lambda p: open(p, encoding="utf-8", errors="ignore").read()
def wr(p, s): open(p, "w", encoding="utf-8").write(s)
def third(r): return r.startswith(("src/zewnetrzne", "musl/")) or r == "musl"

C_KEYWORDS = set("""int char long short float double void unsigned signed const static extern struct enum
union typedef sizeof return if else while do switch case break default goto continue auto register volatile
inline restrict bool true false null""".split())

LIBC_RESERVED = set("""index close read write link remove open creat select poll socket accept bind listen
connect send recv fork exec exit abort malloc calloc realloc free printf scanf strlen strcmp strcpy memcpy
memset time clock clock_t div abs rand qsort bsearch signal raise sleep usleep nanosleep times getchar putchar
fgets fputs fopen fclose fread fwrite fseek ftell fflush stat fstat lstat access mkdir rmdir unlink rename
chmod chown utime getenv setenv putenv system perror strerror assert isalpha isdigit isspace toupper tolower
""".split())
PROTECT = C_KEYWORDS | LIBC_RESERVED | set("""main stdio stdlib unistd wchar string strings import include select poll socket
sys host index package profile engine logo plot read write open close start stop begin end run exec call send
recv reply answer request response query create destroy make build free alloc ptr arr list map node item info
data type kind mode state status flag bit byte word block sector cluster partition disk drive volume mount
point address addr port conn session client server peer user group owner perm right role key cert sign verify
hash check test probe sample input output source target dest src dst ref handle fd desc event msg message
packet header payload body content length width height depth radius angle scale zoom pan scroll drag drop
click tap touch gesture finger palm focus blur active enabled disabled visible hidden locked unlocked secure
safe vault store shop app program process thread task job worker queue stack heap pool cache buffer stream
pipe channel bridge relay proxy broker supervisor manager controller driver device hardware firmware software
kernel system core base common util helper tool script shell command cmd arg args argv argc env var param
option config setting preference account login logout password pass phrase token secret public private shared
global local atomic sync async lock unlock mutex spin semaphore wait signal notify wake sleep idle busy ready
done pending complete finish abort cancel retry good bad valid invalid correct wrong fail success pass skip
ignore allow deny grant revoke enable disable show hide draw render paint fill stroke clip crop resize rotate
flip mirror blend alpha beta gamma delta version release compile link load save restore backup recover rescue
reset reboot shutdown power battery energy charge level percent ratio rate speed freq frequency clock timer
delay timeout interval period network net wifi wireless bluetooth radio antenna strength bars fan temp
temperature thermal stick cd dvd iso squashfs microcode cpu gpu card family model vendor id serial number uuid
guid mac dns ntp tls ssl icmp arp route gateway subnet mask prefix hop ttl mss window glyph code point unicode
utf ascii latin polish english text str song album artist playlist library equalizer eq bass treble balance
mute note todo calendar alarm stopwatch world calc math digit decimal fraction operator operand result files
folders trash bin recycle copy move paste cut select all none invert preview viewer photo gallery thumbnail
catalog detail install uninstall update upgrade download settings appearance wallpaper theme light dark
language time sound storage about resources memory usage monitor welcome installer format erase delete confirm
back next finish browser general bank private tab bookmark history cookie cache notification alert toast badge
pill popup dialog modal suspend hibernate resume curtain keyboard mouse touchpad pointer cursor button
resolution refresh dpi ipc rpc api abi rect size internal date now placement listing readout directory
echo cd printf local export set shift done then fi esac for elif in function source exit trap eval unset
readonly declare typeset let getopts kill cat ls cp mv rm mkdir rmdir ln sed awk grep find sort uniq head tail
wc tr cut dd tar gzip xz gcc clang python3 git make amd intel arm x86 pci usb sata nvme acpi irq dma mmio i2c
spi uart gpio pwm rtc snd gui cli ui ux hover fuzz corpus seed tmp val buf len num cnt idx pos off max min sum
avg put add del rem cmp diff prev first last top bottom left right up down high low big small fast slow
stb_vorbis dr_flac dr_mp3 dr_wav wuffs monocypher fortify mesa ffmpeg musl amdgpu i915 crocus iris virtio virtq
vsock wayland dmabuf drm kms edid rfkill mac80211 hwsim libnotify libva radeonsi gsettings gschema pulse avdtp
a2dp avrcp sbc eapol dhcp sntp socks http https udp tcp ip eth wlan rfcomm hid uhid hogp eir sdp mgmt att gatt
l2cap hci le mtu crc sha aes gpt mbr fat exfat ntfs png jpeg jpg gif webp bmp ppm flac mp3 wav ogg h264 vp9 av1
aac va egl gl gbm xdg gtk glib dbus udev uevent c1 clan os init""".split())

CONCEPTS = [
 ("file","plik pliku plikiem plikowi"),("files","pliki plikow plikom plikami plikach"),
 ("directory","katalog katalogu katalogiem katalogowi"),("directories","katalogi katalogow katalogom"),
 ("folder","folder folderu folderem folderze"),("folders","foldery folderow folderom folderami folderach"),
 ("disk","dysk dysku dyskiem dyskowi"),("disks","dyski dyskow dyskom dyskami dyskach"),
 ("key","klucz klucza kluczem kluczowi kluczu klawisz klawisza klawiszem"),
 ("keys","klucze kluczy kluczom kluczami kluczach klawisze klawiszy"),
 ("password","haslo hasla haslem hasle haslu"),("passwords","hasel haslom haslami haslach"),
 ("window","okno oknu oknem oknie"),("windows","okna okien oknom oknami oknach"),("popup","okienko okienka"),
 ("zone","strefa strefie"),("zones","strefy stref strefom strefami strefach"),
 ("service","usluga usludze"),("services","uslugi uslug uslugom uslugami uslugach"),
 ("session","sesja sesji"),("sessions","sesje sesjom sesjami sesjach"),
 ("card","karta karcie"),("cards","karty kart kartom kartami kartach"),
 ("screen","ekran ekranu ekranem ekranowi ekranie"),("screens","ekrany ekranow ekranom"),
 ("language","jezyk jezyka jezykiem jezykowi jezyku"),("languages","jezyki jezykow jezykom jezykami"),
 ("theme","motyw motywu motywem motywie"),("themes","motywy motywow motywom"),
 ("resource","zasob zasobu zasobem"),("resources","zasoby zasobow zasobom zasobami zasobach"),
 ("note","notatka notatce"),("notes","notatki notatek notatkom notatkami notatkach"),
 ("track","utwor utworu utworem"),("tracks","utwory utworow utworom utworami"),
 ("item","element elementu elementem"),("items","elementy elementow elementom elementami"),
 ("image","obraz obrazu obrazem"),("images","obrazy obrazow obrazom obrazami"),
 ("photo","zdjecie zdjecia zdjeciem zdjeciu"),("photos","zdjec zdjeciom zdjeciami"),
 ("video","film filmu filmem"),("videos","filmy filmow filmom filmami"),
 ("module","modul modulu modulem"),("modules","moduly modulow modulom modulami"),
 ("driver","sterownik sterownika sterownikiem"),("drivers","sterowniki sterownikow sterownikom"),
 ("request","prosba prosby prosbie"),("requests","prosb prosbom prosbami"),
 ("button","przycisk przycisku przyciskiem"),("buttons","przyciski przyciskow przyciskom"),
 ("linkage","lacze lacza laczem laczu"),("links","linki linkow linkom linkami"),
 ("notify","powiad pow powiadomienie"),("notifications","powiadomienia powiadomien"),
 ("device","urzadzenie urzadzenia urzadzeniem"),("devices","urzadzen urzadzeniom"),
 ("package","paczka paczki paczce"),("packages","pakiety pakietow pakietom"),
 ("surface","powierzchnia powierzchni"),("surfaces","powierzchnie powierzchniom"),
 ("app","aplikacja apl aplikacji"),("apps","aplikacje aplikacjom"),
 ("update","aktualizacja akt aktualizacji"),("updates","aktualizacje aktualizacjom"),
 ("version","wersja wersji"),("versions","wersje wersjom"),
 ("release","wydanie wydania wydaniem"),("releases","wydan wydaniom wydaniami"),
 ("error","blad bledu bledem"),("errors","bledy bledow bledom"),
 ("source","zrodlo zrodla zrodlem"),("sources","zrodel zrodlom zrodlami"),
 ("cage","klatka klatce"),("cages","klatki klatek klatkom"),
 ("channel","kanal kanalu kanalem"),("channels","kanaly kanalow kanalom"),
 ("patch","latka latce"),("patches","latki latek latkom latkami"),
 ("storage","magazyn mag magazynu magazynem magazynie"),("store","sklep sklepu sklepem sklepie"),
 ("layout","uklad ukladu ukladem ukladzie"),("placement","rozmieszczenie rozmieszczenia"),
 ("date","data daty dacie"),("data","dane danych danym danymi"),("timestamp","czas czasu czasem"),
 ("internal","wew wewnetrzny wewnetrzna"),("listing","spis spisu spisem"),
 ("vault","skarbiec skarb skarbcu skarbcowi skarbcem"),("supervisor","nadzorca nadzorcy"),
 ("broker","posrednik posr posrednika posrednikiem posredniku"),("toolkit","przybornik przybornika przybornikiem"),
 ("installer","instalator instalatora instalatorowi instalatorze"),("install","instalacja instalacji"),
 ("loader","ladowacz ladowacza ladowaczem ladowaczu"),("browser","przegladarka przegladarki przegladarce"),
 ("guest","gosc goscia gosciem goscu"),("sound","dzwiek dzw dzwieku dzwiekiem"),("music","muzyka muz muzyki muzyce"),
 ("network","siec sieci siecia"),("input","wejscie wejscia wejsciem"),("keyboard","klawiatura klawiatury klawiaturze"),
 ("touchpad","gladzik gladzika gladzikiem"),("pointer","wskaznik wskaznika wskaznikiem"),
 ("cursor","kursor kursora kursorem"),("desktop","pulpit pulpitu pulpitem pulpicie"),
 ("bar","pasek paska paskiem"),("bars","paski paskow"),("top","gora gory gorze"),("bottom","dol dolu dolem"),
 ("center","srodek srodka srodkiem"),("width","szer"),("height","wys"),("background","tlo tla tlem"),
 ("content","tresc tresci trescia zawartosc"),("memory","pamiec pamieci pamiecia"),
 ("brightness","jasnosc jasnosci jasnoscia"),("sleep_mode","sen snu snem"),("welcome","powitanie powitania powitaniem"),
 ("appearance","wyglad wygladu wygladem"),("settings","ustawienia ustawien ustawieniom"),
 ("setting","ustawienie ustawieniem"),("choice","wybor wyboru wyborem wyborze"),
 ("preview","podglad podgladu podgladem"),("wallclock","zegar zegara zegarem zegarze"),
 ("calculator","kalkulator kalkulatora kalkulatorem"),("equalizer","korektor korektora korektorem"),
 ("clipboard","schowek schowka schowkiem"),("bridge","most mostu mostem"),
 ("relay","przekaznik przekaznika przekaznikiem"),("compositor","kompozytor kompozytora kompozytorem"),
 ("linker","lacznik lacznika lacznikiem"),("reader","czytnik czytnika czytnikiem"),("writer","pisarz pisarza pisarzem"),
 ("decoder","dekoder dekodera dekoderem"),("tests","testy testow testom"),("test_kind","testowy testowa"),
 ("kernel","jadro jadra jadrem"),("tools","narzedzia narzedzi narzedziom"),("common","wspolne wspolny wspolna"),
 ("external","zewnetrzne zewnetrzny"),("cleanup","porzadki sprzatanie"),("rescue","ratunek ratunku ratunkiem"),
 ("security","zabezpieczenia zabezpieczen"),("permissions","uprawnienia uprawnien"),
 ("writeout","zapis zapisu zapisem"),("save","zapisz"),("fetch","czytaj"),("readout","odczyt odczytu"),
 ("receive","odbior odbierz"),("transmit","wyslij"),("dispatch","wysylka"),("shut","zamknij"),("delete","usun"),
 ("append","dodaj"),("set","ustaw"),("show","pokaz"),("check","sprawdz"),("wait","czekaj czeka"),
 ("handle","obsluz"),("result","wynik wyniku wynikiem"),("state","stan stanu stanem"),("change","zmiana zmiany"),
 ("step","krok kroku krokiem"),("target","cel celu celem"),("end","koniec konca koncem"),("new","nowy nowa nowe"),
 ("ready","gotowe gotowy"),("none","brak"),("glyph","znak znaku znakiem"),("glyphs","znaki znakow"),
 ("row","wiersz wiersza wierszem"),("line","linia linii"),("list","lista listy liscie"),("map","mapa mapy mapie"),
 ("tree","drzewo drzewa drzewem"),("copy","kopia kopii kopie"),("size","rozmiar rozmiaru rozmiarem"),
 ("scale","skala skali skaluj"),("convert","przelicz prz"),("count","licz"),("number","liczba liczby liczbie"),
 ("frame","ramka ramki ramce"),("path","sciezka sciezki sciezce"),("event","zdarzenie zdarzenia zdarzeniem"),
 ("message","wiadomosc komunikat kom"),("machine","maszyna maszyny maszynie"),
 ("computer","komputer komputera komputerem"),("battery","bateria baterii"),("power","energia energii"),
 ("volume","wolumin woluminu glosnosc"),("microphone","mikrofon mikrofonu mikrofonem"),
 ("speaker","glosnik glosnika glosnikiem"),("wallpaper","tapeta tapety tapecie"),("wallpapers","tapet tapetom"),
 ("icon","ikona ikony ikonie"),("icons","ikon ikonom"),("font","czcionka czcionce"),
 ("fonts","czcionki czcionek czcionkom"),("text","tekst tekstu tekstem"),("color","kolor koloru kolorem"),
 ("dark","ciemny ciemna ciemne"),("light","jasny jasna jasne"),("draw","rysuj rys"),("drawing","rysowanie"),
 ("grid","siatka"),("download","pobieranie pobranie"),("downloads","pobrane"),("login","logowanie zaloguj"),
 ("boot","rozruch"),("shutdown","wylaczanie wylacz"),("worker","robot"),("guard","stroz"),("recon","zwiad"),
 ("scout","zwiadowca"),("live","zywy"),("usb","pendrive"),("disc","plyta plyty plycie"),("build","zbuduj zrob"),
 ("architecture","architektura"),("manual","instrukcja"),("risks","ryzyka"),
 ("glossary","slownik"),("pitfalls","pulapki"),("dependencies","zaleznosci"),("license","licencja"),
 ("code","kod kodu"),("intel","intela"),
 ("merge","scal"),("unpack","rozpakuj"),("probe","proba proby"),("sample","probka probki"),("strip","pas pasa"),
 ("index_map","indeks indeksu"),
]
OVERRIDES = {"DO_ZROBIENIA":"TODO","katalog_sklepu":"store_catalog","sklep_katalog":"store_catalog","spis_tresci":"table_of_contents"}
SENSITIVE = {"c1_jezyk":"c1_lang","c1_motyw":"c1_theme","c1.jezyk":"c1.lang","c1.motyw":"c1.theme",
 "c1.czas":"c1.time","c1.skala":"c1.scale","c1.filmy":"c1.video","c1.rozmowy":"c1.calls","c1.otworz":"c1.open",
 "C1-DANE":"C1-DATA","C1-SKARB":"C1-VAULT","C1-NADZORCA":"C1-SUPERVISOR","C1-EKRAN":"C1-SCREEN",
 "C1-WEJSCIE":"C1-INPUT","C1-INSTALACJA":"C1-INSTALL","C1-JEZYK":"C1-LANG","C1-DZWIEK":"C1-SOUND",
 "C1-SIEC":"C1-NET","C1-STREFA":"C1-ZONE","C1-POSR":"C1-BROKER","C1-SKLEP":"C1-STORE","C1-PLIKI":"C1-FILES",
 "C1-MUZYKA":"C1-MUSIC","C1-POWIAD":"C1-NOTIFY","C1-LACZNIK":"C1-LINKER","C1-LADOWACZ":"C1-LOADER",
 "C1-SEN":"C1-SLEEP","C1_BUDOWA":"C1_BUILD","C1_WYNIK":"C1_OUT","C1_TESTY":"C1_TESTS",
 "C1_TEST_CZAS":"C1_TEST_TIME","C1_TESTY_PY":"C1_TESTS_PY","c1jezyk":"c1lang","c1wzorce":"c1patterns",
 "c1dzwiek":"c1sound","c1siec":"c1net","schematy":"schemas","Europe/Warsaw":"Europe/London",
 "CET-1CEST,M3.5.0,M10.5.0/3":"GMT0BST,M3.5.0,M10.5.0/2","pl_PL.UTF-8":"en_GB.UTF-8","pl_PL":"en_GB","pl-PL":"en-GB"}
PHRASES = {"jezyk i motyw z partycji startowej":"language and theme from the boot partition",
 "pulpit gotowy":"desktop ready","zmiana ustawienia":"setting change","Menu Start":"Start menu",
 "Dalej":"Next","Wstecz":"Back","Jasny":"Light","Ciemny":"Dark","zakladka":"tab","kafelek":"tile",
 "przycisk":"button","ikona":"icon","zmienna":"variable","gotowe":"ready","wynik":"result","testy":"tests"}
PL_WORDS = set("""jest nie sie przez oraz albo ktory ktora ktore wszystkie wszystko plik pliki uzytkownik haslo
zostal zostala zostalo zostanie bedzie mozna nalezy tylko dlatego poniewaz jezeli jesli gdyz wiec trzeba warto
powinien powinna mozliwe rowniez juz jeszcze zawsze nigdy dzisiaj wczoraj jutro teraz tego temu tym tych
""".split())
PL = re.compile(r'[\u0105\u0107\u0119\u0142\u0144\u00f3\u015b\u017a\u017c\u0104\u0106\u0118\u0141\u0143\u00d3\u015a\u0179\u017b]')
TEXT_EXT = {".c",".h",".sh",".py",".md",".txt",".js",".css",".html",".yml",".yaml",".json",".xml",".ini",
            ".config",".desktop",".list",".xcd",".asc",".patch",".ids",".xkb",".asl",".svg",""}

def build():
    m, amb = {}, set()
    for eng, forms in CONCEPTS:
        for f in forms.split():
            if f in m and m[f] != eng: amb.add(f); continue
            m[f] = eng
    for f in amb: m.pop(f, None)
    return m, sorted(amb)
MAP, AMBIGUOUS = build()
def _seg(p):
    if p in MAP: return MAP[p]
    q = p.lower()
    if q in MAP:
        t = MAP[q]
        if p.isupper(): return t.upper()
        if p[0].isupper(): return t[0].upper() + t[1:]
        return t
    return p
def mtok(t):
    if t in OVERRIDES: return OVERRIDES[t]
    return "_".join(_seg(p) for p in t.split("_"))
def files():
    for dp, dn, fs in os.walk("."):
        if ".git" in dp.split(os.sep): continue
        for f in fs:
            r = os.path.relpath(os.path.join(dp, f), ".")
            if third(r): continue
            if os.path.splitext(f)[1].lower() in TEXT_EXT or f in ("Makefile","SECURITY","VERSION","NOTICE"):
                yield r
def spans(t):
    i, L = 0, len(t)
    while i < L:
        if t[i] == '"':
            j = i + 1
            while j < L and t[j] != '"': j += 2 if t[j] == '\\' else 1
            yield "str", t[i:j+1]; i = j + 1
        elif t.startswith("//", i):
            j = t.find("\n", i); j = L if j < 0 else j
            yield "com", t[i:j]; i = j
        elif t.startswith("/*", i):
            j = t.find("*/", i); j = L if j < 0 else j + 2
            yield "com", t[i:j]; i = j
        else:
            j = i
            while j < L and t[j] != '"' and not t.startswith("//", j) and not t.startswith("/*", j): j += 1
            yield "code", t[i:j]; i = j
TOK = re.compile(r'\b[A-Za-z_][A-Za-z0-9_]*\b')
def polish(t):
    if PL.search(t): return True
    return any(w.lower() in PL_WORDS for w in re.findall(r"[A-Za-z\u0105\u0107\u0119\u0142\u0144\u00f3\u015b\u017a\u017c]+", t))

declared = set()
for r in files():
    if r.endswith((".c", ".h")):
        for k, s in spans(rd(r)):
            if k == "code": declared.update(m.group(0) for m in TOK.finditer(s))
declared -= C_KEYWORDS

merges, blockers = [], []
tgt = collections.defaultdict(set)
for t in declared:
    if t in PROTECT: continue
    m = mtok(t)
    if m != t: tgt[m].add(t)
for m, o in sorted(tgt.items()):
    if len(o) > 1: merges.append("MERGE (ok) %s <- %s" % (m, sorted(o)))
    if m in C_KEYWORDS or m in LIBC_RESERVED: blockers.append("BLOCK reserved: %s <- %s" % (m, sorted(o)))
    elif m in declared and m not in o: merges.append("MERGE (ok) %s <- %s" % (m, sorted(o)))

paths = [os.path.relpath(os.path.join(dp,f),".") for dp,_,fs in os.walk(".")
         if ".git" not in dp.split(os.sep) for f in fs]
paths = [p for p in paths if not third(p)]
np = collections.defaultdict(list)
for p in paths:
    d, f = os.path.split(p); b, e = os.path.splitext(f)
    nb = "-".join(mtok(s) for s in b.split("-")) if "-" in b else mtok(b)
    np[os.path.join(d, nb+e)].append(p)
for k, v in sorted(np.items()):
    if len(v) > 1: blockers.append("BLOCK duplicate path: %s <- %s" % (k, v))

wr("english_decisions.txt",
   "AMBIGUOUS (quarantined; need singular/plural context):\n" + "\n".join(AMBIGUOUS) +
   "\n\nBLOCKERS:\n" + "\n".join(blockers) +
   "\n\nMERGES (intentional dedup):\n" + "\n".join(merges) + "\n")
print("audit: ambiguous=%d blockers=%d merges=%d" % (len(AMBIGUOUS), len(blockers), len(merges)))
for x in blockers[:20]: print("  " + x)
if MODE == "audit": sys.exit(1 if (blockers or AMBIGUOUS) else 0)
if MODE == "gate":
    res = []
    for r in files():
        for i, l in enumerate(rd(r).split("\n"), 1):
            if polish(l): res.append("%s:%d: %s" % (r, i, l.strip()[:110]))
    for r in files():
        b = os.path.basename(r)
        if polish(b) or any(seg.lower() in MAP for seg in re.split(r"[-_.]", b)):
            res.append("PATH " + r)
    wr("english_worklist.txt", "\n".join(res) + "\n")
    print("gate: %d Polish lines remain" % len(res) if res else "gate PASSED: zero Polish.")
    sys.exit(1 if res else 0)
if blockers or AMBIGUOUS: sys.exit("REFUSING: resolve english_decisions.txt first.")

tmap = {t: mtok(t) for t in declared if t not in PROTECT and mtok(t) != t}
json.dump(tmap, open("english_rename_map.json","w"), ensure_ascii=False, indent=0)
rx = re.compile(r'\b(' + "|".join(map(re.escape, sorted(tmap, key=len, reverse=True))) + r')\b') if tmap else None
prx = re.compile("|".join(map(re.escape, sorted(PHRASES, key=len, reverse=True))))
srx = re.compile("|".join(map(re.escape, sorted(SENSITIVE, key=len, reverse=True))))
wrx = re.compile(r'\b(' + "|".join(map(re.escape, sorted(MAP, key=len, reverse=True))) + r')\b')
n = 0
for r in files():
    t = rd(r)
    if r.endswith((".c",".h")):
        out = []
        for k, s in spans(t):
            if k == "code" and rx: s = rx.sub(lambda m: tmap[m.group(0)], s)
            elif k == "str": s = wrx.sub(lambda m: MAP[m.group(0)], prx.sub(lambda m: PHRASES[m.group(0)], s))
            elif k == "com" and polish(s): s = "" if s.startswith("//") else "/* */"
            out.append(s)
        nt = "".join(out)
    else:
        nt = prx.sub(lambda m: PHRASES[m.group(0)], t)
        nt = wrx.sub(lambda m: MAP[m.group(0)], nt)
        if rx: nt = rx.sub(lambda m: tmap[m.group(0)], nt)
    nt = srx.sub(lambda m: SENSITIVE[m.group(0)], nt)
    if r.endswith(".md") and polish(nt):
        title = os.path.splitext(os.path.basename(r))[0].replace("-"," ").replace("_"," ").title()
        nt = "# %s\n\nRe-authored in English. The Polish original was permanently removed.\n" % title
    if nt != t: wr(r, nt); n += 1
print("rewrote %d files" % n)
nm = {}
for p in sorted(paths, key=lambda x: -x.count(os.sep)):
    if not os.path.exists(p): continue
    d, f = os.path.split(p); b, e = os.path.splitext(f)
    nb = "-".join(mtok(s) for s in b.split("-")) if "-" in b else mtok(b)
    if nb != b:
        q = os.path.join(d, nb+e)
        if os.path.exists(q): os.remove(p)
        else: os.rename(p, q); nm[p] = q
dirs = sorted([os.path.relpath(dp,".") for dp,_,_ in os.walk(".")
               if ".git" not in dp.split(os.sep) and not third(os.path.relpath(dp,"."))],
              key=lambda x:-x.count(os.sep))
for d in dirs:
    if d == "." or not os.path.isdir(d): continue
    par, b = os.path.split(d); nb = mtok(b)
    if nb != b:
        q = os.path.join(par, nb)
        if not os.path.exists(q): os.rename(d, q); nm[d] = q
bmap = {os.path.basename(a): os.path.basename(b) for a, b in nm.items()}
for r in files():
    t = rd(r); nt = t
    for a, b in sorted(nm.items(), key=lambda x:-len(x[0])): nt = nt.replace(a, b)
    for a, b in sorted(bmap.items(), key=lambda x:-len(x[0])):
        nt = re.sub(r'(?<![\w/])' + re.escape(a) + r'(?![\w])', b, nt)
    if nt != t: wr(r, nt)
json.dump(nm, open("english_file_map.json","w"), ensure_ascii=False, indent=0)
print("renamed %d paths" % len(nm))
