/* Lo que un programa de Pacto compilado a WebAssembly le pide al sistema (WASI, preview 1), hecho con la biblioteca de C.
   Aquí el WebAssembly ya es C (wasm2c), así que esto es el resto del programa: su main, la consola y los ficheros.
   Vale para AmigaOS 4, MorphOS y Linux.

   La memoria del programa es little-endian. En una máquina big-endian wasm2c la guarda del revés, el byte 0 al final, para
   que los números se lean de una vez: por eso aquí todo se lee y se escribe byte a byte, con lee8 y pon8.

   Los ficheros: solo los de la carpeta en la que se lanza y las de dentro, que es lo que deja la llave de disco de Pacto.
   En un Amiga, "Work:" o una "/" al principio saldrían de ella: no se abren. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "awav.h"

/* La pila: las funciones que hace wasm2c usan mucha. Cada sistema la pide a su manera. */
#if defined(__amigaos4__)
static const char __attribute__((used)) pila[] = "$STACK: 8388608";
#elif defined(__MORPHOS__)
unsigned long __stack = 8388608;
/* El arranque de C apunta aquí las tablas de excepciones de C++, si las hay. No las hay; y sin esto el enlazador deja esos
   saltos en la dirección 0, a más de los 32 MB que alcanza un salto de PowerPC en un programa tan grande. */
void __register_frame_info(const void *a, void *b) { (void)a; (void)b; }
void *__deregister_frame_info(const void *a) { (void)a; return 0; }
#endif

enum { BIEN = 0, MAL_DESCRIPTOR = 8, YA_ESTA = 20, MAL_DATO = 28, FALLO = 29, SIN_HUECO = 33, NO_ESTA = 44, NO_SE_PUEDE = 58, FUERA = 76 };
enum { CARPETA = 3, FICHERO = 4, CONSOLA = 2 };
enum { HUECOS = 32, LARGO_RUTA = 1024 };

/* Lo abierto. Del 0 al 2, la consola; el 3, la carpeta de la que cuelga todo. */
typedef struct { int clase; FILE *f; DIR *d; u64 leidas; char ruta[LARGO_RUTA]; } Abierto;
static Abierto abiertos[HUECOS];
enum { RAIZ = 3 };
#if defined(__linux__)
#define AQUI "."
#else
#define AQUI ""                                             /* (en un Amiga, la carpeta en la que se está) */
#endif

struct w2c_wasi__snapshot__preview1 { w2c_awav *programa; };
typedef struct w2c_wasi__snapshot__preview1 Wasi;

/* ---- la memoria del programa ---- */

static wasm_rt_memory_t *mem(Wasi *w) { return w2c_awav_memory(w->programa); }

static void corta(const char *por) { fflush(stdout); fprintf(stderr, "chipnotik: %s\n", por); exit(20); }

/* Dónde está el byte `a`; si se sale de la memoria, se acaba el programa. */
static u8 *sitio(Wasi *w, u64 a) {
    wasm_rt_memory_t *m = mem(w);
    if (a >= m->size) corta("una dirección se sale de la memoria");
#if WABT_BIG_ENDIAN
    return m->data_end - a - 1;
#else
    return m->data + a;
#endif
}

static u8 lee8(Wasi *w, u64 a) { return *sitio(w, a); }
static void pon8(Wasi *w, u64 a, u8 v) { *sitio(w, a) = v; }
static u32 lee32(Wasi *w, u64 a) { u32 v = 0; int i; for (i = 3; i >= 0; i--) v = v << 8 | lee8(w, a + i); return v; }
static void pon32(Wasi *w, u64 a, u32 v) { int i; for (i = 0; i < 4; i++) pon8(w, a + i, (u8)(v >> (8 * i))); }
static void pon64(Wasi *w, u64 a, u64 v) { pon32(w, a, (u32)v); pon32(w, a + 4, (u32)(v >> 32)); }
static void borra(Wasi *w, u64 a, u32 n) { u32 i; for (i = 0; i < n; i++) pon8(w, a + i, 0); }

/* Una ruta que da el programa, con la carpeta de la que cuelga. Devuelve un error de WASI, o BIEN. */
static u32 ruta(Wasi *w, u32 dir, u32 a, u32 n, char *sale) {
    u32 i, k = (u32)strlen(abiertos[dir].ruta), trozo = 0;
    if (n + k + 2 > LARGO_RUTA || n + k + 2 < n) return MAL_DATO;
    memcpy(sale, abiertos[dir].ruta, k);
    if (k) sale[k++] = '/';
    for (i = 0; i < n; i++) {
        char c = (char)lee8(w, (u64)a + i);
        if (!c) return MAL_DATO;
#if !defined(__linux__)
        if (c == ':') return FUERA;
#endif
        /* Un trozo vacío o ".." es subir de carpeta, y uno que es "." no es nada. */
        if (c == '/') {
            if (trozo == 0) return FUERA;
            if (trozo == 1 && sale[k - 1] == '.') { k--; trozo = 0; continue; }
            if (trozo == 2 && sale[k - 1] == '.' && sale[k - 2] == '.') return FUERA;
            trozo = 0;
        } else trozo++;
        sale[k++] = c;
    }
    if (trozo == 1 && sale[k - 1] == '.') k--;
    if (trozo == 2 && sale[k - 1] == '.' && sale[k - 2] == '.') return FUERA;
    while (k && sale[k - 1] == '/') k--;
    sale[k] = 0;
    return BIEN;
}

static int vale(u32 d) { return d < HUECOS && abiertos[d].clase; }

/* ---- lo que pide el programa ---- */

u32 w2c_wasi__snapshot__preview1_args_get(Wasi *w, u32 lista, u32 textos) { (void)w; (void)lista; (void)textos; return BIEN; }
u32 w2c_wasi__snapshot__preview1_args_sizes_get(Wasi *w, u32 n, u32 bytes) { pon32(w, n, 0); pon32(w, bytes, 0); return BIEN; }
u32 w2c_wasi__snapshot__preview1_environ_get(Wasi *w, u32 lista, u32 textos) { (void)w; (void)lista; (void)textos; return BIEN; }
u32 w2c_wasi__snapshot__preview1_environ_sizes_get(Wasi *w, u32 n, u32 bytes) { pon32(w, n, 0); pon32(w, bytes, 0); return BIEN; }

u32 w2c_wasi__snapshot__preview1_clock_time_get(Wasi *w, u32 reloj, u64 fina, u32 sale) {
    u64 t = reloj == 0 ? (u64)time(NULL) * 1000000000u : (u64)clock() * (1000000000u / CLOCKS_PER_SEC);
    (void)fina;
    pon64(w, sale, t);
    return BIEN;
}

u32 w2c_wasi__snapshot__preview1_fd_close(Wasi *w, u32 d) {
    int mal = 0;
    (void)w;
    if (!vale(d) || d <= RAIZ) return MAL_DESCRIPTOR;
    if (abiertos[d].f) mal = fclose(abiertos[d].f);
    if (abiertos[d].d) closedir(abiertos[d].d);
    memset(&abiertos[d], 0, sizeof abiertos[d]);
    return mal ? FALLO : BIEN;
}

u32 w2c_wasi__snapshot__preview1_fd_fdstat_get(Wasi *w, u32 d, u32 sale) {
    if (!vale(d)) return MAL_DESCRIPTOR;
    borra(w, sale, 24);
    pon8(w, sale, (u8)abiertos[d].clase);
    pon64(w, sale + 8, ~(u64)0);
    pon64(w, sale + 16, ~(u64)0);
    return BIEN;
}

static void ficha(Wasi *w, u32 sale, int clase, u64 bytes) {
    borra(w, sale, 64);
    pon8(w, (u64)sale + 16, (u8)clase);
    pon64(w, (u64)sale + 24, 1);
    pon64(w, (u64)sale + 32, bytes);
}

u32 w2c_wasi__snapshot__preview1_fd_filestat_get(Wasi *w, u32 d, u32 sale) {
    long aqui, fin = 0;
    if (!vale(d)) return MAL_DESCRIPTOR;
    if (abiertos[d].clase == FICHERO) {
        aqui = ftell(abiertos[d].f);
        if (aqui < 0 || fseek(abiertos[d].f, 0, SEEK_END) || (fin = ftell(abiertos[d].f)) < 0) return FALLO;
        if (fseek(abiertos[d].f, aqui, SEEK_SET)) return FALLO;
    }
    ficha(w, sale, abiertos[d].clase, (u64)fin);
    return BIEN;
}

u32 w2c_wasi__snapshot__preview1_path_filestat_get(Wasi *w, u32 d, u32 modo, u32 a, u32 n, u32 sale) {
    char r[LARGO_RUTA];
    struct stat s;
    u32 mal;
    (void)modo;
    if (!vale(d) || abiertos[d].clase != CARPETA) return MAL_DESCRIPTOR;
    if ((mal = ruta(w, d, a, n, r))) return mal;
    if (stat(r[0] ? r : AQUI, &s)) return NO_ESTA;
    ficha(w, sale, S_ISDIR(s.st_mode) ? CARPETA : FICHERO, (u64)s.st_size);
    return BIEN;
}

u32 w2c_wasi__snapshot__preview1_fd_prestat_get(Wasi *w, u32 d, u32 sale) {
    if (d != RAIZ) return MAL_DESCRIPTOR;
    pon32(w, sale, 0);
    pon32(w, (u64)sale + 4, 1);
    return BIEN;
}

u32 w2c_wasi__snapshot__preview1_fd_prestat_dir_name(Wasi *w, u32 d, u32 a, u32 n) {
    if (d != RAIZ) return MAL_DESCRIPTOR;
    if (n) pon8(w, a, '.');
    return BIEN;
}

/* Leer y escribir: a trozos, y del revés si la máquina guarda la memoria del revés. */
static u32 pasa(Wasi *w, u32 d, u32 trozos, u32 n, u32 sale, int escribe) {
    static u8 bolsa[16384];
    u32 i, j, total = 0;
    FILE *f;
    if (!vale(d) || !(f = abiertos[d].f)) return MAL_DESCRIPTOR;
    for (i = 0; i < n; i++) {
        u32 a = lee32(w, (u64)trozos + 8 * (u64)i), falta = lee32(w, (u64)trozos + 8 * (u64)i + 4);
        while (falta) {
            u32 c = falta < sizeof bolsa ? falta : (u32)sizeof bolsa, hecho;
            if (escribe) {
                for (j = 0; j < c; j++) bolsa[j] = lee8(w, (u64)a + j);
                hecho = (u32)fwrite(bolsa, 1, c, f);
                if (hecho < c) return FALLO;
            } else if (d == 0) {
                /* La consola, línea a línea: sin esperar a que se llene la bolsa. */
                if (!fgets((char *)bolsa, (int)(c < 2 ? 2 : c), f)) { pon32(w, sale, total); return BIEN; }
                hecho = (u32)strlen((char *)bolsa);
                for (j = 0; j < hecho; j++) pon8(w, (u64)a + j, bolsa[j]);
                pon32(w, sale, total + hecho);
                return BIEN;
            } else {
                hecho = (u32)fread(bolsa, 1, c, f);
                if (hecho < c && ferror(f)) return FALLO;
                for (j = 0; j < hecho; j++) pon8(w, (u64)a + j, bolsa[j]);
            }
            total += hecho; a += hecho; falta -= hecho;
            if (hecho < c) { pon32(w, sale, total); return BIEN; }
        }
    }
    if (escribe && d <= 2) fflush(f);
    pon32(w, sale, total);
    return BIEN;
}

u32 w2c_wasi__snapshot__preview1_fd_read(Wasi *w, u32 d, u32 trozos, u32 n, u32 sale) { return pasa(w, d, trozos, n, sale, 0); }
u32 w2c_wasi__snapshot__preview1_fd_write(Wasi *w, u32 d, u32 trozos, u32 n, u32 sale) { return pasa(w, d, trozos, n, sale, 1); }

/* Lo que hay en una carpeta, desde la entrada `desde`. La que no cabe entera va cortada, como manda WASI. */
u32 w2c_wasi__snapshot__preview1_fd_readdir(Wasi *w, u32 d, u32 a, u32 cabe, u64 desde, u32 sale) {
    u32 usado = 0;
    if (!vale(d) || !abiertos[d].d) return MAL_DESCRIPTOR;
    if (desde < abiertos[d].leidas) { rewinddir(abiertos[d].d); abiertos[d].leidas = 0; }
    while (usado < cabe) {
        struct dirent *e = readdir(abiertos[d].d);
        u8 cab[24];
        u32 i, n;
        char r[LARGO_RUTA + 300];
        struct stat s;
        if (!e) break;
        abiertos[d].leidas++;
        if (abiertos[d].leidas <= desde) continue;
        n = (u32)strlen(e->d_name);
        memset(cab, 0, sizeof cab);
        for (i = 0; i < 8; i++) cab[i] = (u8)(abiertos[d].leidas >> (8 * i));
        for (i = 0; i < 8; i++) cab[8 + i] = cab[i];
        for (i = 0; i < 4; i++) cab[16 + i] = (u8)(n >> (8 * i));
        i = (u32)strlen(abiertos[d].ruta);
        snprintf(r, sizeof r, "%s%s%s", abiertos[d].ruta, i ? "/" : "", e->d_name);
        cab[20] = !stat(r, &s) && S_ISDIR(s.st_mode) ? CARPETA : FICHERO;
        for (i = 0; i < 24 && usado < cabe; i++) pon8(w, (u64)a + usado++, cab[i]);
        for (i = 0; i < n && usado < cabe; i++) pon8(w, (u64)a + usado++, (u8)e->d_name[i]);
    }
    pon32(w, sale, usado);
    return BIEN;
}

u32 w2c_wasi__snapshot__preview1_path_open(Wasi *w, u32 d, u32 modo, u32 a, u32 n, u32 como, u64 derechos, u64 heredados, u32 banderas, u32 sale) {
    enum { CREA = 1, DE_CARPETA = 2, NUEVO = 4, VACIA = 8, AL_FINAL = 1, LEER = 2, ESCRIBIR = 64 };
    u32 k = RAIZ + 1, mal;
    struct stat s;
    char r[LARGO_RUTA];
    (void)modo; (void)heredados;
    if (!vale(d) || abiertos[d].clase != CARPETA) return MAL_DESCRIPTOR;
    if ((mal = ruta(w, d, a, n, r))) return mal;
    while (k < HUECOS && abiertos[k].clase) k++;
    if (k == HUECOS) return SIN_HUECO;
    if (como & DE_CARPETA || !r[0] || (!stat(r, &s) && S_ISDIR(s.st_mode))) {
        if (!(abiertos[k].d = opendir(r[0] ? r : AQUI))) return NO_ESTA;
        abiertos[k].clase = CARPETA;
    } else {
        const char *m = "rb";
        if (derechos & ESCRIBIR) {
            FILE *hay = fopen(r, "rb");
            if (hay) fclose(hay);
            if (hay && como & NUEVO) return YA_ESTA;
            if (!hay && !(como & CREA)) return NO_ESTA;
            m = banderas & AL_FINAL ? "ab" : como & VACIA || !hay ? (derechos & LEER ? "w+b" : "wb") : "r+b";
        }
        if (!(abiertos[k].f = fopen(r, m))) return NO_ESTA;
        abiertos[k].clase = FICHERO;
    }
    strcpy(abiertos[k].ruta, r);
    pon32(w, sale, k);
    return BIEN;
}

u32 w2c_wasi__snapshot__preview1_path_readlink(Wasi *w, u32 d, u32 a, u32 n, u32 b, u32 cabe, u32 sale) {
    (void)w; (void)d; (void)a; (void)n; (void)b; (void)cabe; (void)sale;
    return NO_SE_PUEDE;
}

void w2c_wasi__snapshot__preview1_proc_exit(Wasi *w, u32 codigo) { (void)w; fflush(stdout); exit((int)codigo); }

/* Un fallo que en WebAssembly acaba el programa: salirse de la memoria, dividir por cero... */
void corto_fallo(wasm_rt_trap_t que) { corta(wasm_rt_strerror(que)); }

int main(void) {
    static w2c_awav programa;
    Wasi w;
    int i;
    w.programa = &programa;
    for (i = 0; i < 3; i++) abiertos[i].clase = CONSOLA;
    abiertos[0].f = stdin; abiertos[1].f = stdout; abiertos[2].f = stderr;
    abiertos[RAIZ].clase = CARPETA;
    wasm_rt_init();
    wasm2c_awav_instantiate(&programa, &w);
    w2c_awav_0x5Fstart(&programa);
    fflush(stdout);
    return 0;
}
