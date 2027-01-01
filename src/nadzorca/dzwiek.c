/* C1 nadzorca — sound (ADR 0054 T1): the channels of the sound service. The card and its nodes: dzwiek_karta.c.
 *  - The clients (c1_dzwiek.h, C1_DZW_KLIENCI): a new socketpair for each, the service's end with the client's row and UID
 *    (DZWIEK_KLIENT), the client's end: gui on its fd 5 (DZWIEK_KANAL), Ustawienia on its fd 4 (the section Dźwięk),
 *    Muzyka, the test program in TEST_GNIAZDO, and the VMM of each zone with a window on its fd 7 (for its guest's
 *    virtio-snd; the zone's number with it, and whether it may hear the microphone: its session's switch). Both ends check
 *    the sender. A new service, a new gui, new Ustawienia or a new zone: the channel again. The download zone gets none
 *    (no window, nothing to play). */
#include "nadzorca.h"

#include "c1_dzwiek.h"

int dzwiek_kanal = -1; /* our end of the service's fd 3 (KN_OD since 0.18.1: its only request is DZWIEK_OBUDZ) */
int uevent_dzwiek;      /* a kernel event of "sound" since the last loop pass (urzadzenia.c) */
static int gui_wyslano, ustawienia_wyslano, muzyka_wyslano;
static int strefa_wyslano[C1_STREFY_MAKS + 1];

/* A new service: the card and the clients again (KANAL_DZWIEKU, kanaly.h). */
void dzwiek_nowy_kanal(void)
{
    dzwiek_karta_nowa_usluga();
    gui_wyslano = ustawienia_wyslano = muzyka_wyslano = 0;
    memset(strefa_wyslano, 0, sizeof strefa_wyslano);
    bt_nowy_dzwiek();
}

/* Zone nr's channel ended (strefy_siec.c): its next VMM gets a channel of its own. */
void dzwiek_strefa_koniec(int nr)
{
    if (nr >= 1 && nr <= C1_STREFY_MAKS)
        strefa_wyslano[nr] = 0;
}

/* A new gui (KANAL_BATERII's new channel): its channel to the service again. */
void dzwiek_nowy_gui(void)
{
    gui_wyslano = 0;
}

/* New Ustawienia (KANAL_USTAWIEN's new channel): its channel to the service again. */
void dzwiek_nowe_ustawienia(void)
{
    ustawienia_wyslano = 0;
}

/* A new Muzyka (KANAL_MUZYKI's new channel, 0.17.5): its channel to the service again. */
void dzwiek_nowa_muzyka(void)
{
    muzyka_wyslano = 0;
}

/* The service's fd 3: it may only ask for the card's PCM nodes again (DZWIEK_OBUDZ, dzwiek_karta.c) — it closes them
 * when nobody needs them and when a jack changes, so that the codec sleeps and the kernel sets it up anew. */
void obsluz_dzwiek(void)
{
    for (int i = 0; i < 8 && dzwiek_kanal >= 0; i++) {
        struct c1_komunikat k;
        enum c1_odbior_wynik w = c1_odbierz_komunikat(dzwiek_kanal, C1_UID_DZWIEK, C1_KIER_DO_NADZORCY, &k, NULL);
        if (w == C1_ODB_PUSTO)
            return;
        if (w == C1_ODB_KONIEC) {
            close(dzwiek_kanal);
            dzwiek_kanal = -1;
        } else if (w == C1_ODB_JEST && k.typ == C1_KOM_DZWIEK_OBUDZ) {
            dzwiek_karta_prosba(k.a);
        } else {
            c1_log(TAG, "dźwięk: odrzucono prośbę usługi");
        }
    }
}

/* A new channel of client `rodzaj` (C1_DZW_KLIENT_*) with UID `uid` (a zone's: its number, `mikrofon` 1 — it may hear
 * the microphone, 0.13.5 step 2): the service gets its end, we return the client's. */
static int kanal_klienta(int rodzaj, int uid, int strefa, int mikrofon)
{
    struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_DZWIEK_KLIENT, 0, rodzaj, uid, strefa, mikrofon, 0);
    int para[2], tak = 1;
    if (dzwiek_kanal < 0 || c1_kanal_utworz(para) != 0) /* para[0] checks its sender: the service's end */
        return -1;
    if (setsockopt(para[1], SOL_SOCKET, SO_PASSCRED, &tak, sizeof tak) != 0 ||
        c1_kanal_wyslij(dzwiek_kanal, &k, sizeof k, para[0]) != 0) {
        c1_log(TAG, "dźwięk: kanał klienta %s: %s", c1_dzw_klient_nazwa(rodzaj), strerror(errno));
        close(para[0]);
        close(para[1]);
        return -1;
    }
    close(para[0]);
    return para[1];
}

/* TEST_DZWIEK: the test program as a client (its UID 0) — as itself (`rodzaj` 0), or, 0.13.5, as another row, to see
 * what the service refuses it (a zone: zone 1, `mikrofon` as nadzorca would say); -1 without the service. */
int dzwiek_dla_testu(int rodzaj, int mikrofon)
{
    int strefa = rodzaj == C1_DZW_KLIENT_STREFA;
    return kanal_klienta(rodzaj ? rodzaj : C1_DZW_KLIENT_TEST, 0, strefa, strefa ? mikrofon : 0);
}

/* 0.31.5 (ADR 0127): bluetooth plays what the service mixes in the headphones it is connected to. */
int dzwiek_dla_bluetooth(void)
{
    return kanal_klienta(C1_DZW_KLIENT_BLUETOOTH, C1_UID_BLUETOOTH, 0, 0);
}

/* A client's channel in DZWIEK_KANAL on `kanal` (ours to it): 1 when sent (or the client is not there to get one). A
 * zone's (0.13.5 step 2): may it hear the microphone — as its VMM started (strefa_mikrofon, strefy.c). */
static int dla_klienta(int kanal, int rodzaj, int uid, int strefa)
{
    struct c1_komunikat k = c1_komunikat_nowy(C1_KOM_DZWIEK_KANAL, 0, 0, 0, 0, 0, 0);
    int fd;
    if (kanal < 0)
        return 0;
    fd = kanal_klienta(rodzaj, uid, strefa, strefa >= 1 && strefa <= C1_STREFY_MAKS ? strefa_mikrofon[strefa] : 0);
    if (fd < 0)
        return 0;
    if (c1_kanal_wyslij(kanal, &k, sizeof k, fd) != 0) {
        /* 0.25.6: not sent (the client's channel full for a moment) — tried again on the next loop; before, the client
         * stayed without the service until it started again ("Brak karty dźwiękowej" on the pill). Our end closes: the
         * service drops its half. */
        c1_log(TAG, "dźwięk: kanał dla %s: %s — ponowię", c1_dzw_klient_nazwa(rodzaj), strerror(errno));
        close(fd);
        return 0;
    }
    close(fd);
    return 1;
}

/* Every loop: the card (dzwiek_karta.c), then the clients that wait for a channel. */
void dzwiek_okresowe(double t)
{
    int zdarzenie = uevent_dzwiek;
    uevent_dzwiek = 0;
    if (dzwiek_kanal < 0)
        return;
    dzwiek_karta_okresowe(t, zdarzenie);
    if (!gui_wyslano)
        gui_wyslano = dla_klienta(bateria_kanal, C1_DZW_KLIENT_GUI, C1_UID_GUI, 0);
    if (!ustawienia_wyslano)
        ustawienia_wyslano = dla_klienta(ustaw_kanal, C1_DZW_KLIENT_USTAWIENIA, C1_UID_USTAWIENIA, 0);
    if (!muzyka_wyslano)
        muzyka_wyslano = dla_klienta(muzyka_kanal, C1_DZW_KLIENT_MUZYKA, C1_UID_MUZYKA, 0);
    for (int nr = 1; nr <= C1_STREFY_MAKS; nr++) /* step 3: the VMMs of the zones (0.14.0: whose row lets them play) */
        if (!strefa_wyslano[nr] && c1_strefa_moze(c1_strefa(nr), C1_ZGODA_GLOSNIKI) && strefa_kanal[nr] >= 0)
            strefa_wyslano[nr] = dla_klienta(strefa_kanal[nr], C1_DZW_KLIENT_STREFA, c1_strefa(nr)->uid, nr);
}
