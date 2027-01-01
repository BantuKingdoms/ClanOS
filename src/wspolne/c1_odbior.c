/* C1 — receiving one checked message. See c1_odbior.h. */
#include "c1_odbior.h"

#include <string.h>
#include <unistd.h>

#include "c1_kanal.h"

enum c1_odbior_wynik c1_odbierz_komunikat(int gniazdo, uid_t uid, enum c1_kanal_kierunek kier, struct c1_komunikat *k, int *fd)
{
    struct c1_odebrane o;
    enum c1_kanal_wynik w = c1_kanal_odbierz(gniazdo, &o);
    int z_fd;
    memset(k, 0, sizeof *k);
    if (fd != NULL)
        *fd = -1;
    if (w == C1_KANAL_PUSTO)
        return C1_ODB_PUSTO;
    if (w != C1_KANAL_KOMUNIKAT)
        return C1_ODB_KONIEC;
    if (o.obciete || !o.ma_nadawce || o.uid != uid || c1_komunikat_sprawdz(o.dane, o.dlugosc, kier, k) != 0) {
        if (o.fd >= 0)
            close(o.fd);
        return C1_ODB_ODRZUCONY;
    }
    z_fd = c1_komunikat_ma_deskryptor(k, kier);
    if ((o.fd >= 0) != z_fd || (z_fd && fd == NULL)) {
        if (o.fd >= 0)
            close(o.fd);
        memset(k, 0, sizeof *k);
        return C1_ODB_ODRZUCONY;
    }
    if (fd != NULL)
        *fd = o.fd;
    return C1_ODB_JEST;
}
