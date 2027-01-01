// Las preferencias, y lo que se puede elegir en AmigaOS 4 y MorphOS, para bibliotecas/sistema.pacto. El programa enseña lo que aquí se
// le cuente sin saber qué es. De momento, por qué unidad de AHI suena: unos auriculares, por ejemplo, se ponen en una de ellas en las
// preferencias de AHI, y así Chipnotik va por ahí y lo demás no.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define UNIDADES 4                                       // las que se configuran en las preferencias de AHI: de la 0 a la 3

const uint8_t *pacto_sistema_opciones(void);
bool pacto_sistema_pon(const uint8_t *clave, const uint8_t *valor);
const uint8_t *pacto_sistema_lee(const uint8_t *clave);
bool pacto_sistema_guarda(const uint8_t *clave, const uint8_t *valor);
void pacto_sistema_empieza(void);
int pacto_sistema_unidad(void);                          // la que se eligió la última vez, para bibliotecas/sdl_puente.c
// Escribe un fichero de ENVARC:Chipnotik aparte y lo cambia de golpe. También para bibliotecas/red_puente.c.
bool pacto_sistema_escribe(const char *nombre, const char *d, size_t n);

// Lo dan bibliotecas/sdl_puente.c, que va siempre con este
bool pacto_sdl_pon_unidad(int unidad);
int pacto_sdl_unidad(void);

// ---- Lo guardado: una línea "clave=valor" por cada una. Esto y lo que sigue no usan nada del sistema: se prueban en Linux con
// pruebas/sistema.c.

#define CUANTAS 32
#define LARGO 300
#define TOPE (CUANTAS * (LARGO + 40))

static struct { char clave[32]; char valor[LARGO]; } guardadas[CUANTAS];
static int cuantas = -1;                                 // -1: sin leer todavía

// Ni vacía, ni con nada que parta la línea.
static bool es_clave(const char *c) {
    size_t n = strlen(c);
    if (!n || n >= sizeof guardadas[0].clave) return false;
    for (; *c; c++) if ((*c < 'a' || *c > 'z') && *c != '_') return false;
    return true;
}
static bool es_valor(const char *v) {
    if (strlen(v) >= LARGO) return false;
    for (; *v; v++) if ((unsigned char)*v < 32 || *v == 127) return false;
    return true;
}

static bool apunta(const char *clave, const char *valor) {
    int i = 0;
    if (!es_clave(clave) || !es_valor(valor)) return false;
    while (i < cuantas && strcmp(guardadas[i].clave, clave)) i++;
    if (i == CUANTAS) return false;
    if (i == cuantas) cuantas++;
    strcpy(guardadas[i].clave, clave);
    strcpy(guardadas[i].valor, valor);
    return true;
}

// `b` acaba en cero, y se parte.
static void reparte(char *b) {
    char *l, *sigue, *v;
    cuantas = 0;
    for (l = b; l && *l; l = sigue) {
        if ((sigue = strchr(l, '\n'))) *sigue++ = 0;
        if ((v = strchr(l, '='))) { *v++ = 0; apunta(l, v); }
    }
}

// Todas, para escribirlas. En `b` caben TOPE bytes. Da lo que ocupan.
static size_t junta(char *b) {
    size_t n = 0;
    int i;
    for (i = 0; i < cuantas; i++) {
        size_t c = strlen(guardadas[i].clave), v = strlen(guardadas[i].valor);
        memcpy(b + n, guardadas[i].clave, c); n += c;
        b[n++] = '=';
        memcpy(b + n, guardadas[i].valor, v); n += v;
        b[n++] = '\n';
    }
    return n;
}

// ---- Las unidades de AHI

static uint32_t cuatro(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

// El modo de sonido de cada unidad, de las preferencias de AHI: un fichero IFF "PREF" con un trozo "AHIU" por unidad. `hay` dice las que
// están. De un fichero que no se entienda no sale ninguna.
static void lee_unidades(const uint8_t *b, size_t n, bool *hay, uint32_t *modo) {
    size_t i = 12;
    memset(hay, 0, UNIDADES * sizeof *hay);
    if (n < 12 || memcmp(b, "FORM", 4) || memcmp(b + 8, "PREF", 4)) return;
    while (n - i >= 8) {
        uint32_t mide = cuatro(b + i + 4);
        if (mide > n - i - 8) return;
        if (!memcmp(b + i, "AHIU", 4) && mide >= 8 && b[i + 8] < UNIDADES) { hay[b[i + 8]] = true; modo[b[i + 8]] = cuatro(b + i + 12); }
        i += 8 + mide;
        if (mide & 1 && i < n) i++;
    }
}

static char texto[4096];
static size_t lleva;

static void pega(const char *t) { size_t n = strlen(t); if (lleva + n < sizeof texto) { memcpy(texto + lleva, t, n + 1); lleva += n; } }
// Lo que da el sistema viene con un byte por letra, y el programa quiere UTF-8. Lo que partiría la línea, fuera.
static void pega_latin(const char *t) {
    for (; *t; t++) {
        unsigned char c = (unsigned char)*t;
        char s[3] = { (char)c, 0, 0 };
        if (c < 32 || (c >= 127 && c < 160)) continue;
        if (c >= 160) { s[0] = (char)(0xC0 | c >> 6); s[1] = (char)(0x80 | (c & 63)); }
        pega(s);
    }
}

// Una línea por unidad: qué es, su clave, el letrero que la encabeza, su valor, si está puesta y lo que dice. `nombre` es el de su modo,
// o "" si no se sabe. Sin preferencias de AHI todas van con el modo que elija AHI, y no hay nada que decir de ninguna.
static void pon_unidad(int u, bool puesta, bool hay, const char *nombre) {
    char n[2] = { (char)('0' + u), 0 };
    pega("una-de\tsalida\tSalida de sonido (AHI)\t"); pega(n);
    pega(puesta ? "\tsi\tUnidad " : "\tno\tUnidad "); pega(n);
    if (*nombre) { pega(": "); pega_latin(nombre); }
    else if (!hay) pega(" (sin configurar)");
    pega("\n");
}

static int es_unidad(const char *v) { return v[0] >= '0' && v[0] < '0' + UNIDADES && !v[1] ? v[0] - '0' : -1; }

#if defined(__amigaos4__) || defined(__MORPHOS__)

#define __USE_INLINE__
#include <devices/ahi.h>
#include <exec/memory.h>
#include <proto/ahi.h>
#include <proto/dos.h>
#include <proto/exec.h>

#ifdef __amigaos4__
#define DeleteFile(n) Delete(n)                          // así se llaman allí
#define FIBF_EXECUTE EXDF_NO_EXECUTE
#endif

#define CAJON "ENVARC:Chipnotik"

// Lo que haya en un fichero, hasta `cabe` bytes. Da cuántos, o 0.
static size_t lee_fichero(const char *nombre, void *d, size_t cabe) {
    BPTR f = Open(nombre, MODE_OLDFILE);
    LONG n;
    if (!f) return 0;
    n = Read(f, d, (LONG)cabe);
    Close(f);
    return n > 0 ? (size_t)n : 0;
}

bool pacto_sistema_escribe(const char *nombre, const char *d, size_t n) {
    char buena[100] = CAJON "/", nueva[110];
    bool bien;
    BPTR f;
    if (strlen(nombre) > 60) return false;
    strcat(buena, nombre);
    strcpy(nueva, buena);
    strcat(nueva, ".nueva");
    if ((f = CreateDir(CAJON))) UnLock(f);               // (si ya está, no hace nada)
    if (!(f = Open(nueva, MODE_NEWFILE))) return false;
    bien = Write(f, (APTR)d, (LONG)n) == (LONG)n;
    bien = Close(f) && bien;
    // Que nadie más lo lea, donde el disco sepa de eso. Rename no pisa: se quita antes el de antes.
    if (bien) { SetProtection(nueva, FIBF_EXECUTE); DeleteFile(buena); bien = Rename(nueva, buena); }
    if (!bien) DeleteFile(nueva);
    return bien;
}

static const char *lee(const char *clave) {
    int i;
    if (cuantas < 0) {
        static char b[TOPE + 1];
        b[lee_fichero(CAJON "/preferencias", b, TOPE)] = 0;
        reparte(b);
    }
    for (i = 0; i < cuantas; i++) if (!strcmp(guardadas[i].clave, clave)) return guardadas[i].valor;
    return "";
}

const uint8_t *pacto_sistema_lee(const uint8_t *clave) { return (const uint8_t *)lee((const char *)clave); }

bool pacto_sistema_guarda(const uint8_t *clave, const uint8_t *valor) {
    static char b[TOPE];
    lee("");                                             // (para no perder las demás)
    return apunta((const char *)clave, (const char *)valor) && pacto_sistema_escribe("preferencias", b, junta(b));
}

int pacto_sistema_unidad(void) { int u = es_unidad(lee("salida")); return u < 0 ? 0 : u; }

const uint8_t *pacto_sistema_opciones(void) {
    static uint8_t b[8192];
    bool hay[UNIDADES], alguna = false;
    uint32_t modo[UNIDADES] = { 0 };
    char nombre[UNIDADES][80];
    struct MsgPort *p = CreateMsgPort();
    struct AHIRequest *q = p ? (struct AHIRequest *)CreateIORequest(p, sizeof *q) : NULL;
    int u;
    lee_unidades(b, lee_fichero("ENV:Sys/ahi.prefs", b, sizeof b), hay, modo);
    memset(nombre, 0, sizeof nombre);
    // Los nombres los sabe AHI. Abierto sin unidad no toca el sonido.
    if (q) {
        q->ahir_Version = 4;
        if (!OpenDevice(AHINAME, AHI_NO_UNIT, (struct IORequest *)q, 0)) {
            struct Library *AHIBase = (struct Library *)q->ahir_Std.io_Device;
#ifdef __amigaos4__
            struct AHIIFace *IAHI = (struct AHIIFace *)GetInterface(AHIBase, "main", 1, NULL);
            if (IAHI)
#endif
            for (u = 0; u < UNIDADES; u++) if (hay[u] && modo[u] != AHI_DEFAULT_ID) {
                struct TagItem que[] = { { AHIDB_BufferLen, sizeof nombre[u] - 1 }, { AHIDB_Name, (ULONG)nombre[u] }, { TAG_DONE, 0 } };
                if (!AHI_GetAudioAttrsA(modo[u], NULL, que)) nombre[u][0] = 0;
            }
#ifdef __amigaos4__
            if (IAHI) DropInterface((struct Interface *)IAHI);
#endif
            CloseDevice((struct IORequest *)q);
        }
        DeleteIORequest((struct IORequest *)q);
    }
    if (p) DeleteMsgPort(p);
    lleva = 0;
    texto[0] = 0;
    for (u = 0; u < UNIDADES; u++) alguna = alguna || hay[u];
    for (u = 0; u < UNIDADES; u++) pon_unidad(u, u == pacto_sdl_unidad(), hay[u] || !alguna, nombre[u]);
    return (const uint8_t *)texto;
}

bool pacto_sistema_pon(const uint8_t *clave, const uint8_t *valor) {
    int u = es_unidad((const char *)valor);
    return !strcmp((const char *)clave, "salida") && u >= 0 && pacto_sdl_pon_unidad(u);
}

// La unidad ya se ha puesto al abrir el sonido: aquí no queda nada.
void pacto_sistema_empieza(void) {}

#endif
