// Lo de SQLite que Pacto no puede llamar directamente, como en Chipnotik, y cómo se leen y escriben sus ficheros en AmigaOS 4 y
// MorphOS: SQLite solo trae lo de Unix y Windows. Se compila con SQLITE_OS_OTHER.
#include <sqlite3.h>
#include <stdint.h>

// SQLITE_TRANSIENT: SQLite copia el texto antes de volver, así que no guarda punteros de Pacto.
int32_t pacto_sqlite_texto(sqlite3_stmt *s, int32_t i, const uint8_t *p, uint64_t n) {
    return sqlite3_bind_text64(s, i, (const char *)p, n, SQLITE_TRANSIENT, SQLITE_UTF8);
}

// Cierra lo que se escapa de la carpeta de la llave: sin ATTACH ni VACUUM INTO, sin extensiones, y sin fiarse del
// esquema de un fichero ajeno.
int32_t pacto_sqlite_encierra(sqlite3 *db) {
    int r;
    sqlite3_limit(db, SQLITE_LIMIT_ATTACHED, 0);
    r = sqlite3_db_config(db, SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION, 0, (int *)0);
    if (r == SQLITE_OK) r = sqlite3_db_config(db, SQLITE_DBCONFIG_DEFENSIVE, 1, (int *)0);
    if (r == SQLITE_OK) r = sqlite3_db_config(db, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, (int *)0);
    if (r == SQLITE_OK) r = sqlite3_busy_timeout(db, 5000);
    return r;
}

#if defined(__amigaos4__) || defined(__MORPHOS__)

#define __USE_INLINE__
#include <dos/dos.h>
#include <proto/dos.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef __amigaos4__
// Los nombres nuevos de lo mismo.
#define DeleteFile Delete
#define ACCESS_READ SHARED_LOCK
#define SetFileSize(f, n, como) (ChangeFileSize(f, n, como) ? 0 : -1)
static LONG Seek(BPTR f, LONG a, LONG como) {
    LONG antes = (LONG)GetFilePosition(f);
    return ChangeFilePosition(f, a, como) ? antes : -1;
}
#endif

#define LARGO 1024

typedef struct Fichero {
    sqlite3_file base;
    struct Fichero *otro;                                // el siguiente de los abiertos
    BPTR f;
    LONG mide;
    int borra;                                           // al cerrarlo
    char ruta[LARGO];
} Fichero;

// Las rutas llegan en UTF-8, y el disco las tiene de un byte por letra.
static int de_aqui(const char *s, char *d) {
    size_t k = 0;
    for (; *s; s++) {
        uint8_t c = (uint8_t)*s;
        if (c >= 0x80) {
            if ((c & 0xFC) != 0xC0 || (s[1] & 0xC0) != 0x80) return 0;
            c = (uint8_t)(c << 6 | (*++s & 0x3F));
        }
        if (k + 1 >= LARGO) return 0;
        d[k++] = (char)c;
    }
    d[k] = 0;
    return 1;
}

static Fichero *abiertos;

static int cierra(sqlite3_file *x) {
    Fichero *p = (Fichero *)x, **q = &abiertos;
    while (*q && *q != p) q = &(*q)->otro;
    if (*q) *q = p->otro;
    if (p->f) Close(p->f);
    p->f = 0;
    if (p->borra) DeleteFile(p->ruta);
    return SQLITE_OK;
}
// Si el programa acaba de golpe, el sistema no cierra sus ficheros, y la colección no se podría abrir hasta reiniciar la máquina. Lo que
// quedara a medias lo deshace SQLite con su diario, la próxima vez.
static void cierra_al_salir(void) { while (abiertos) cierra(&abiertos->base); }

static int lee(sqlite3_file *x, void *a, int n, sqlite3_int64 de) {
    Fichero *p = (Fichero *)x;
    LONG k = 0;
    if (de < p->mide) {
        if (Seek(p->f, (LONG)de, OFFSET_BEGINNING) < 0 || (k = Read(p->f, a, n)) < 0) return SQLITE_IOERR_READ;
    }
    if (k == n) return SQLITE_OK;
    memset((char *)a + k, 0, (size_t)(n - k));           // SQLite lo pide así
    return SQLITE_IOERR_SHORT_READ;
}
static int escribe(sqlite3_file *x, const void *a, int n, sqlite3_int64 de) {
    static const char nada[512];
    Fichero *p = (Fichero *)x;
    if (de + n > 0x7fffffff) return SQLITE_FULL;
    if (Seek(p->f, de < p->mide ? (LONG)de : p->mide, OFFSET_BEGINNING) < 0) return SQLITE_IOERR_WRITE;
    // Más allá del final, aquí no se puede escribir sin rellenar antes.
    while (p->mide < de) {
        LONG k = de - p->mide > (LONG)sizeof nada ? (LONG)sizeof nada : (LONG)(de - p->mide);
        if (Write(p->f, (APTR)nada, k) != k) return SQLITE_FULL;
        p->mide += k;
    }
    if (Write(p->f, (APTR)a, n) != n) return SQLITE_FULL;
    if (de + n > p->mide) p->mide = (LONG)de + n;
    return SQLITE_OK;
}
static int corta(sqlite3_file *x, sqlite3_int64 n) {
    Fichero *p = (Fichero *)x;
    if (n >= p->mide) return SQLITE_OK;
    // (falla si se está más allá del nuevo final)
    if (Seek(p->f, 0, OFFSET_BEGINNING) < 0 || SetFileSize(p->f, (LONG)n, OFFSET_BEGINNING) < 0) return SQLITE_IOERR_TRUNCATE;
    p->mide = (LONG)n;
    return SQLITE_OK;
}
static int guarda(sqlite3_file *x, int como) { (void)x; (void)como; return SQLITE_OK; }
static int largo(sqlite3_file *x, sqlite3_int64 *n) { *n = ((Fichero *)x)->mide; return SQLITE_OK; }
// El fichero se abre en exclusiva: no hay con quién repartírselo.
static int cierro(sqlite3_file *x, int como) { (void)x; (void)como; return SQLITE_OK; }
static int hay_cierre(sqlite3_file *x, int *hay) { (void)x; *hay = 0; return SQLITE_OK; }
static int control(sqlite3_file *x, int que, void *a) { (void)x; (void)que; (void)a; return SQLITE_NOTFOUND; }
static int sector(sqlite3_file *x) { (void)x; return 0; }
static int modos(sqlite3_file *x) { (void)x; return 0; }

static int borra(sqlite3_vfs *v, const char *n, int carpeta) {
    char r[LARGO];
    (void)v; (void)carpeta;
    if (!de_aqui(n, r)) return SQLITE_IOERR_DELETE;
    if (DeleteFile(r)) return SQLITE_OK;
    return IoErr() == ERROR_OBJECT_NOT_FOUND ? SQLITE_IOERR_DELETE_NOENT : SQLITE_IOERR_DELETE;
}
static int esta(sqlite3_vfs *v, const char *n, int que, int *si) {
    char r[LARGO];
    BPTR l = 0;
    (void)v; (void)que;
    *si = de_aqui(n, r) && (l = Lock(r, ACCESS_READ));
    if (l) UnLock(l);
    // Uno abierto en exclusiva no se deja mirar, pero está.
    else if (IoErr() == ERROR_OBJECT_IN_USE) *si = 1;
    return SQLITE_OK;
}
static int abre(sqlite3_vfs *v, const char *n, sqlite3_file *x, int modo, int *sale) {
    static const sqlite3_io_methods metodos = { 1, cierra, lee, escribe, corta, guarda, largo, cierro, cierro, hay_cierre, control, sector, modos,
        0, 0, 0, 0, 0, 0 };
    Fichero *p = (Fichero *)x;
    (void)v;
    memset(p, 0, sizeof *p);
    if (!n || !de_aqui(n, p->ruta)) return SQLITE_CANTOPEN;     // (lo de paso va en memoria: SQLITE_TEMP_STORE=3)
    if (!(modo & SQLITE_OPEN_EXCLUSIVE)) p->f = Open(p->ruta, MODE_OLDFILE);
    if (!p->f && modo & SQLITE_OPEN_CREATE && (modo & SQLITE_OPEN_EXCLUSIVE || IoErr() == ERROR_OBJECT_NOT_FOUND)) p->f = Open(p->ruta, MODE_NEWFILE);
    if (!p->f) return SQLITE_CANTOPEN;
    // Dos Chipnotik a la vez con la misma colección la estropearían: el segundo no la abre.
    if (modo & SQLITE_OPEN_READWRITE && !ChangeMode(CHANGE_FH, p->f, EXCLUSIVE_LOCK)) { Close(p->f); p->f = 0; return SQLITE_CANTOPEN; }
    if (Seek(p->f, 0, OFFSET_END) < 0 || (p->mide = Seek(p->f, 0, OFFSET_BEGINNING)) < 0) { Close(p->f); p->f = 0; return SQLITE_CANTOPEN; }
    p->borra = !!(modo & SQLITE_OPEN_DELETEONCLOSE);
    p->otro = abiertos;
    abiertos = p;
    p->base.pMethods = &metodos;
    if (sale) *sale = modo;
    return SQLITE_OK;
}
// Llegan enteras: las da `ruta_c`.
static int entera(sqlite3_vfs *v, const char *n, int cabe, char *d) {
    (void)v;
    if (strlen(n) >= (size_t)cabe) return SQLITE_CANTOPEN;
    strcpy(d, n);
    return SQLITE_OK;
}
static int azar(sqlite3_vfs *v, int n, char *d) {
    static uint32_t s;
    struct DateStamp t;
    int i;
    (void)v;
    DateStamp(&t);
    s ^= (uint32_t)(t.ds_Days * 86413 + t.ds_Minute * 3607 + t.ds_Tick) ^ (uint32_t)(uintptr_t)&t;
    // (para los números de sus diarios, no para secretos)
    for (i = 0; i < n; i++) { s = s * 1664525 + 1013904223; d[i] = (char)(s >> 24); }
    return n;
}
static int duerme(sqlite3_vfs *v, int us) { (void)v; Delay(us / 20000 + 1); return us; }
static int hora64(sqlite3_vfs *v, sqlite3_int64 *t) { (void)v; *t = 210866760000000LL + (sqlite3_int64)time(0) * 1000; return SQLITE_OK; }
static int hora(sqlite3_vfs *v, double *t) { sqlite3_int64 x; hora64(v, &x); *t = (double)x / 86400000.0; return SQLITE_OK; }
static int fallo(sqlite3_vfs *v, int n, char *d) { (void)v; (void)n; (void)d; return (int)IoErr(); }

int sqlite3_os_init(void) {
    static sqlite3_vfs v = { 2, sizeof(Fichero), LARGO, 0, "amiga", 0, abre, borra, esta, entera, 0, 0, 0, 0, azar, duerme, hora, fallo, hora64, 0, 0, 0 };
    static int apuntado;
    if (!apuntado) { apuntado = 1; atexit(cierra_al_salir); }
    return sqlite3_vfs_register(&v, 1);
}
int sqlite3_os_end(void) { return SQLITE_OK; }

#endif
