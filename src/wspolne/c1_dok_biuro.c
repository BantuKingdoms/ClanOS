/* C1 — the documents of office programs told by their first bytes (split from c1_dok_typ.c in 0.28.7): packages (ZIP,
 * OLE2) and the older binary formats. Everything LibreOffice of the Sklep opens gets a type here or in c1_dok_tekst.c;
 * a format without a type of its own is "Dokument", "Arkusz", "Prezentacja" or "Rysunek". Untrusted bytes: nothing is
 * read past `n` (fuzz_dokument.c). See c1_dok_rozp.h. */
#include "c1_bytes.h"
#include "c1_dok_rozp.h"
#include "c1_dokument.h"

#define ZIP_NAGLOWEK 30 /* a local header of a ZIP up to the name of its entry */

/* A ZIP whose first entry is "mimetype", not compressed: the kind of the document in plain text (OpenDocument, OpenOffice
 * 1.x, EPUB, CorelDRAW). A template has the kind of its document. */
static int z_rodzajem(const uint8_t *p, size_t n)
{
    static const struct {
        const char *rodzaj;
        int typ;
    } rodzaje[] = { { "application/vnd.oasis.opendocument.text", C1_TYP_ODT },
                    { "application/vnd.oasis.opendocument.spreadsheet", C1_TYP_ODS },
                    { "application/vnd.oasis.opendocument.presentation", C1_TYP_ODP },
                    { "application/vnd.oasis.opendocument.graphics", C1_TYP_ODG },
                    { "application/vnd.oasis.opendocument.formula", C1_TYP_DOKUMENT },
                    { "application/vnd.sun.xml.writer", C1_TYP_DOKUMENT },
                    { "application/vnd.sun.xml.calc", C1_TYP_ARKUSZ },
                    { "application/vnd.sun.xml.impress", C1_TYP_PREZENTACJA },
                    { "application/vnd.sun.xml.draw", C1_TYP_RYSUNEK },
                    { "application/x-vnd.corel.", C1_TYP_RYSUNEK },
                    { "application/epub+zip", C1_TYP_EPUB } };
    size_t dl;
    if (n < ZIP_NAGLOWEK || c1_read16(p + 26) != 8 || !c1_zaczyna(p + ZIP_NAGLOWEK, n - ZIP_NAGLOWEK, "mimetype"))
        return 0;
    dl = ZIP_NAGLOWEK + 8 + (size_t)c1_read16(p + 28);
    for (size_t i = 0; n > dl && i < sizeof rodzaje / sizeof rodzaje[0]; i++)
        if (c1_zaczyna(p + dl, n - dl, rodzaje[i].rodzaj))
            return rodzaje[i].typ;
    return 0;
}

/* The next local header of a ZIP in p[i..n), or n. Found by its mark: an entry written as a stream does not say its size
 * before its data. */
static size_t zip_nastepny(const uint8_t *p, size_t n, size_t i)
{
    while (i + ZIP_NAGLOWEK <= n) {
        const uint8_t *z = memchr(p + i, 'P', n - ZIP_NAGLOWEK - i + 1);
        if (z == NULL)
            return n;
        i = (size_t)(z - p);
        if (memcmp(z, "PK\x03\x04", 4) == 0)
            return i;
        i++;
    }
    return n;
}

/* Office Open XML (Word, Excel, PowerPoint since 2007, Visio since 2013): a ZIP with the parts of a package and a folder
 * of the program. Its first entry already belongs to the package — an ordinary ZIP with a .docx inside is an archive. */
static int openxml(const uint8_t *p, size_t n)
{
    static const struct {
        const char *folder;
        int typ;
    } programy[] = { { "word/", C1_TYP_DOCX }, { "xl/", C1_TYP_XLSX }, { "ppt/", C1_TYP_PPTX }, { "visio/", C1_TYP_RYSUNEK } };
    static const char *const czesci[] = { "[Content_Types].xml", "_rels/.rels" };
    int typ = 0, pakiet = 0;
    for (size_t i = 0; i < n; i = zip_nastepny(p, n, i + 1)) {
        const uint8_t *nazwa;
        size_t zostalo;
        int znana = 0;
        if (n - i < ZIP_NAGLOWEK)
            break;
        nazwa = p + i + ZIP_NAGLOWEK;
        zostalo = n - i - ZIP_NAGLOWEK;
        for (size_t k = 0; k < sizeof programy / sizeof programy[0]; k++)
            if (c1_zaczyna(nazwa, zostalo, programy[k].folder)) {
                typ = typ != 0 ? typ : programy[k].typ;
                znana = 1;
            }
        for (size_t k = 0; k < sizeof czesci / sizeof czesci[0]; k++)
            if (c1_zaczyna(nazwa, zostalo, czesci[k]))
                pakiet = znana = 1;
        if (i == 0 && !znana && !c1_zaczyna(nazwa, zostalo, "docProps/") && !c1_zaczyna(nazwa, zostalo, "customXml/"))
            return 0;
        if (typ != 0 && pakiet)
            return typ;
    }
    return 0;
}

/* iWork (Pages, Numbers, Keynote): since 2013 parts "Index/….iwa", before that "index.xml" or "index.apxl" beside a
 * picture for QuickLook. Only Keynote names its slides; Pages and Numbers look the same from outside — "Dokument". */
static int iwork(const uint8_t *p, size_t n)
{
    int nowy = 0, indeks = 0, podglad = 0;
    for (size_t i = 0; i + ZIP_NAGLOWEK < n; i = zip_nastepny(p, n, i + 1)) {
        const uint8_t *nazwa = p + i + ZIP_NAGLOWEK;
        size_t zostalo = n - i - ZIP_NAGLOWEK;
        if (c1_zaczyna(nazwa, zostalo, "Index/Slide") || c1_zaczyna(nazwa, zostalo, "index.apxl"))
            return C1_TYP_PREZENTACJA;
        nowy |= c1_zaczyna(nazwa, zostalo, "Index/Document.iwa");
        indeks |= c1_zaczyna(nazwa, zostalo, "index.xml");
        podglad |= c1_zaczyna(nazwa, zostalo, "QuickLook/");
    }
    return nowy || (indeks && podglad) ? C1_TYP_DOKUMENT : 0;
}

int c1_dok_zip(const uint8_t *p, size_t n)
{
    int typ = z_rodzajem(p, n);
    if (typ == 0)
        typ = openxml(p, n);
    if (typ == 0)
        typ = iwork(p, n);
    return typ != 0 ? typ : C1_TYP_ZIP;
}

/* ---- OLE2: a file system of its own inside the file ---- */

#define OLE_WPIS 128      /* one entry of its directory */
#define OLE_SEKTOROW 64   /* of the directory, at most: the root's own streams are among the first */
#define OLE_KONIEC 0xfffffff0u /* a sector number from here on is a mark, not a place */

struct ole {
    const uint8_t *p;
    size_t n, sektor;            /* the bytes read; the size of a sector */
    size_t katalog[OLE_SEKTOROW]; /* where each sector of the directory starts */
    size_t n_katalog;
};

/* Where sector `nr` starts, or 0 when it is not (whole) among the bytes read. */
static size_t ole_sektor(const struct ole *o, uint32_t nr)
{
    size_t od;
    if (nr >= OLE_KONIEC || nr >= o->n / o->sektor)
        return 0;
    od = ((size_t)nr + 1) * o->sektor;
    return od + o->sektor <= o->n ? od : 0;
}

/* The directory's sectors, one after another through the table of sectors (its first 109 parts are in the header). */
static void ole_katalog(struct ole *o)
{
    size_t w_sektorze = o->sektor / 4;
    uint32_t nr = c1_read32(o->p + 48);
    o->n_katalog = 0;
    while (o->n_katalog < OLE_SEKTOROW) {
        size_t miejsce = ole_sektor(o, nr), tablica;
        if (miejsce == 0)
            return;
        o->katalog[o->n_katalog++] = miejsce;
        if (nr / w_sektorze >= 109)
            return;
        tablica = ole_sektor(o, c1_read32(o->p + 76 + 4 * (nr / w_sektorze)));
        if (tablica == 0)
            return;
        nr = c1_read32(o->p + tablica + 4 * (nr % w_sektorze));
    }
}

/* The entry `nr` of the directory, NULL when it was not read. */
static const uint8_t *ole_wpis(const struct ole *o, uint32_t nr)
{
    size_t w_sektorze = o->sektor / OLE_WPIS;
    return nr / w_sektorze < o->n_katalog ? o->p + o->katalog[nr / w_sektorze] + nr % w_sektorze * OLE_WPIS : NULL;
}

/* 1 when the entry's name (UTF-16) is `t`, or only starts with it when `t` ends with "*". */
static int ole_nazwa(const uint8_t *wpis, const char *t)
{
    size_t i;
    for (i = 0; t[i] != '\0' && t[i] != '*'; i++)
        if (wpis[2 * i] != (uint8_t)t[i] || wpis[2 * i + 1] != 0)
            return 0;
    return t[i] == '*' || (wpis[2 * i] == 0 && wpis[2 * i + 1] == 0);
}

/* What the root of the directory holds. Only its own streams count: a document with a sheet inside has the sheet's
 * streams deeper. They hang on it as a binary tree: child at 76, left and right at 68 and 72. */
static int ole_korzen(const struct ole *o)
{
    static const struct {
        const char *strumien;
        int typ;
    } strumienie[] = { { "WordDocument", C1_TYP_DOC }, { "Workbook", C1_TYP_XLS }, { "Book", C1_TYP_XLS },
                       { "PowerPoint Document", C1_TYP_PPT }, { "VisioDocument", C1_TYP_RYSUNEK },
                       { "Quill", C1_TYP_RYSUNEK }, { "MatOST", C1_TYP_DOKUMENT }, { "StarWriterDocument", C1_TYP_DOKUMENT },
                       { "StarCalcDocument", C1_TYP_ARKUSZ }, { "StarDrawDocument*", C1_TYP_RYSUNEK } };
    uint32_t stos[32];
    const uint8_t *w = ole_wpis(o, 0);
    int na_stosie = 0;
    if (w == NULL)
        return 0;
    stos[na_stosie++] = c1_read32(w + 76);
    for (int krok = 0; na_stosie > 0 && krok < 256; krok++) { /* a tree that goes round ends here */
        w = ole_wpis(o, stos[--na_stosie]);
        if (w == NULL)
            continue;
        for (size_t s = 0; s < sizeof strumienie / sizeof strumienie[0]; s++)
            if (ole_nazwa(w, strumienie[s].strumien))
                return strumienie[s].typ;
        if (na_stosie + 2 <= (int)(sizeof stos / sizeof stos[0])) {
            stos[na_stosie++] = c1_read32(w + 68);
            stos[na_stosie++] = c1_read32(w + 72);
        }
    }
    return 0;
}

int c1_dok_ole(const uint8_t *p, size_t n)
{
    struct ole o = { p, n, 0, { 0 }, 0 };
    int typ;
    if (n < 512 || (c1_read16(p + 30) != 9 && c1_read16(p + 30) != 12))
        return 0;
    o.sektor = (size_t)1 << c1_read16(p + 30);
    ole_katalog(&o);
    if ((typ = ole_korzen(&o)) != 0)
        return typ;
    if (n < o.sektor + 8) /* the directory past `n`: the first sector of data tells (its marks are those `file` knows) */
        return 0;
    p += o.sektor;
    if (p[0] == 0xec && p[1] == 0xa5)
        return C1_TYP_DOC;
    if (p[0] == 0x09 && p[1] == 0x08 && p[2] <= 0x10 && p[3] == 0 && p[4] == 0 && (p[5] == 5 || p[5] == 6))
        return C1_TYP_XLS;
    return (p[0] == 0 || p[0] == 0x0f) && p[1] == 0 && p[2] == 0xe8 && p[3] == 0x03 ? C1_TYP_PPT : 0;
}

/* ---- other binary formats ---- */

/* dBase and its kin: the version, a date that exists, a header of whole 32-byte fields closed by 0x0d (Visual FoxPro adds
 * 263 bytes after it), a record of two bytes or more. */
static int dbase(const uint8_t *p, size_t n)
{
    static const uint8_t wersje[] = { 0x03, 0x30, 0x31, 0x83, 0x8b, 0xf5 };
    size_t naglowek, koniec;
    if (n < 66 || memchr(wersje, p[0], sizeof wersje) == NULL || p[2] < 1 || p[2] > 12 || p[3] < 1 || p[3] > 31 ||
        c1_read16(p + 10) < 2)
        return 0;
    naglowek = c1_read16(p + 8);
    koniec = p[0] == 0x30 || p[0] == 0x31 ? naglowek - 263 : naglowek;
    if (naglowek < 65 || koniec > naglowek || koniec % 32 != 1 || koniec < 65)
        return 0;
    return n < koniec || p[koniec - 1] == 0x0d;
}

int c1_dok_binarny(const uint8_t *p, size_t n)
{
    static const struct {
        uint8_t dl, typ;
        uint8_t b[8];
    } znaki[] = {
        { 4, C1_TYP_TIFF, { 'I', 'I', 42, 0 } }, { 4, C1_TYP_TIFF, { 'M', 'M', 0, 42 } },
        { 6, C1_TYP_RYSUNEK, { '8', 'B', 'P', 'S', 0, 1 } },                                       /* Photoshop */
        { 4, C1_TYP_RYSUNEK, { 0xd7, 0xcd, 0xc6, 0x9a } }, { 6, C1_TYP_RYSUNEK, { 1, 0, 9, 0, 0, 3 } }, /* WMF */
        { 4, C1_TYP_RYSUNEK, { 0xc5, 0xd0, 0xd3, 0xc6 } },                                         /* EPS with a preview */
        { 8, C1_TYP_RYSUNEK, { 0, 0, 'M', 'M', 'X', 'P', 'R', '3' } },                             /* QuarkXPress */
        { 8, C1_TYP_RYSUNEK, { 0, 0, 'I', 'I', 'X', 'P', 'R', '3' } },
        { 6, C1_TYP_DOKUMENT, { 0x31, 0xbe, 0, 0, 0, 0xab } },                                     /* Write (Windows 3) */
        { 6, C1_TYP_ARKUSZ, { 0, 0, 2, 0, 4, 4 } }, { 6, C1_TYP_ARKUSZ, { 0, 0, 2, 0, 6, 4 } },    /* Lotus 1-2-3 */
        { 8, C1_TYP_ARKUSZ, { 0, 0, 0x1a, 0, 0, 0x10, 4, 0 } }, { 8, C1_TYP_ARKUSZ, { 0, 0, 0x1a, 0, 2, 0x10, 4, 0 } },
        { 6, C1_TYP_ARKUSZ, { 0, 0, 2, 0, 0x20, 0x51 } }, { 6, C1_TYP_ARKUSZ, { 0, 0, 2, 0, 1, 0x10 } }, /* Quattro Pro */
        { 6, C1_TYP_ARKUSZ, { 0, 0, 2, 0, 2, 0x10 } }, { 6, C1_TYP_ARKUSZ, { 0xff, 0, 2, 0, 4, 4 } },   /* …Works */
        { 4, C1_TYP_XLS, { 9, 0, 4, 0 } }, { 4, C1_TYP_XLS, { 9, 2, 6, 0 } }, { 4, C1_TYP_XLS, { 9, 4, 6, 0 } }, /* Excel 2–4 */
    };
    for (size_t i = 0; i < sizeof znaki / sizeof znaki[0]; i++)
        if (n >= znaki[i].dl && memcmp(p, znaki[i].b, znaki[i].dl) == 0)
            return znaki[i].typ;
    if (n >= 16 && memcmp(p, "\xffWPC", 4) == 0) /* WordPerfect: the kind of file at 9 (22: a drawing, WPG) */
        return p[9] == 22 ? C1_TYP_RYSUNEK : C1_TYP_DOKUMENT;
    if (n >= 44 && memcmp(p, "\x01\0\0", 4) == 0 && memcmp(p + 40, " EMF", 4) == 0)
        return C1_TYP_RYSUNEK;
    return dbase(p, n) ? C1_TYP_ARKUSZ : 0;
}
