// El puerto ARexx "CHIPNOTIK", para bibliotecas/amiga.pacto: por él, otro programa (un navegador, un guion) dice qué tocar. Las
// órdenes están en docs/AREXX.md y son las del Chipnotik del Amiga de siempre.
//
// Lo que llega viene de otro programa y no se da por bueno: se mira entero antes de usarlo, y una orden rara se rechaza. Funciona
// también sin rexxsyslib.library: entonces dice si ha ido bien, pero no puede devolver un texto.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct PactoPuerto PactoPuerto;

PactoPuerto *pacto_puerto_abre(void);
void pacto_puerto_cierra(PactoPuerto *p);
int32_t pacto_puerto_pide(PactoPuerto *p);
const char *pacto_puerto_que(PactoPuerto *p);
void pacto_puerto_contesta(PactoPuerto *p, int32_t rc, const uint8_t *texto);
const char *pacto_red_motivo(void);                      // en bibliotecas/red_puente.c
const char *pacto_sdl_senala(const uint8_t *ruta);        // y estas cuatro, en bibliotecas/sdl_puente.c
void pacto_sdl_asoma(void);
void pacto_sdl_minimo(int32_t an, int32_t al);
void pacto_sdl_trozo(int32_t x, int32_t y, int32_t an, int32_t al);

#if defined(__amigaos4__) || defined(__MORPHOS__)

#define __USE_INLINE__
#include <dos/dos.h>
#include <dos/var.h>
#include <exec/memory.h>
#include <exec/ports.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/rexxsyslib.h>
#include <rexx/errors.h>
#include <rexx/storage.h>
#include <stdlib.h>
#include <string.h>
#include "version.h"                                     // VERSION_AQUI: la escribe construir.sh

#define NOMBRE "CHIPNOTIK"
#define VERSION "Chipnotik " VERSION_AQUI
enum { LARGA = 1100 };                                   // una orden: una ruta no pasa de 1023

struct Library *RexxSysBase;
#ifdef __amigaos4__
struct RexxSysIFace *IRexxSys;
#endif

struct PactoPuerto {
    struct MsgPort *p;
    struct RexxMsg *va;                                  // la que se está atendiendo, si es de otro programa
    char que[LARGA + 1];                                 // lo que lleva detrás del verbo, sin comillas
    char que8[2 * LARGA + 1];                            // y en UTF-8
    char error[256];                                     // por qué falló la última que falló
    char *primeras;                                      // los ficheros con los que se ha abierto, uno por línea
    size_t va_por;
};

static bool puesto;                                      // el puerto está a la vista, para quitarlo si el programa acaba de golpe
static PactoPuerto *el_mio;
extern unsigned long pacto_otra_senal;                   // en bibliotecas/sdl_puente.c: despierta a quien espera un evento

static void suelta(PactoPuerto *p) {
    struct Message *m;
    if (puesto) { RemPort(p->p); puesto = false; pacto_otra_senal = 0; }
    if (p->va) { p->va->rm_Result1 = 20; p->va->rm_Result2 = 0; ReplyMsg((struct Message *)p->va); p->va = NULL; }
    if (p->p) {
        // Lo que quede en la cola se contesta: quien lo mandó está esperando.
        while ((m = GetMsg(p->p))) {
            if (m->mn_Node.ln_Name && !strcmp(m->mn_Node.ln_Name, "REXX")) { ((struct RexxMsg *)m)->rm_Result1 = 20; ((struct RexxMsg *)m)->rm_Result2 = 0; }
            ReplyMsg(m);
        }
        DeleteMsgPort(p->p);
        p->p = NULL;
    }
#ifdef __amigaos4__
    if (IRexxSys) DropInterface((struct Interface *)IRexxSys);
    IRexxSys = NULL;
#endif
    if (RexxSysBase) CloseLibrary((struct Library *)RexxSysBase);
    RexxSysBase = NULL;
}
static void suelta_al_salir(void) { if (el_mio) suelta(el_mio); }

// Los ficheros que le ha dejado el lanzador en una variable.
static void primeras(PactoPuerto *p) {
    static char b[16384];
    LONG n = GetVar("CHIPNOTIK_ABRE", b, sizeof b, GVF_LOCAL_ONLY);
    if (n > 0 && n < (LONG)sizeof b && (p->primeras = malloc((size_t)n + 1))) { memcpy(p->primeras, b, (size_t)n); p->primeras[n] = 0; }
}

PactoPuerto *pacto_puerto_abre(void) {
    PactoPuerto *p = calloc(1, sizeof *p);
    bool ya;
    if (!p) return NULL;
    primeras(p);
    // Si una ruta es de un disco que no está, que falle, en vez de pedirlo en pantalla: pararía la música.
#ifdef __amigaos4__
    SetProcWindow((APTR)-1);
#else
    ((struct Process *)FindTask(NULL))->pr_WindowPtr = (APTR)-1;
#endif
    RexxSysBase = (void *)OpenLibrary("rexxsyslib.library", 0);
#ifdef __amigaos4__
    if (RexxSysBase && !(IRexxSys = (struct RexxSysIFace *)GetInterface(RexxSysBase, "main", 1, NULL))) { CloseLibrary(RexxSysBase); RexxSysBase = NULL; }
#endif
    el_mio = p;
    atexit(suelta_al_salir);
    if ((p->p = CreateMsgPort())) {
        p->p->mp_Node.ln_Name = (char *)NOMBRE;
        p->p->mp_Node.ln_Pri = 0;
        Forbid();
        if (!(ya = FindPort(NOMBRE) != NULL)) AddPort(p->p);
        Permit();
        puesto = !ya;                                    // (si ya hay otro, este se queda sin que nadie le hable)
        if (puesto) pacto_otra_senal = 1UL << p->p->mp_SigBit;
    }
    return p;
}

void pacto_puerto_cierra(PactoPuerto *p) {
    if (!p) return;
    suelta(p);
    if (el_mio == p) el_mio = NULL;
    free(p->primeras);
    free(p);
}

static char mayuscula(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }

// ¿Es ese el verbo? Da lo que va detrás, sin espacios delante, o NULL.
static const char *verbo(const char *o, const char *cual) {
    while (*cual && mayuscula(*o) == *cual) { o++; cual++; }
    if (*cual || (*o && *o != ' ')) return NULL;
    while (*o == ' ') o++;
    return o;
}

static void contesta(PactoPuerto *p, int32_t rc, const char *texto) {
    struct RexxMsg *m = p->va;
    if (rc >= 10) { strncpy(p->error, texto, sizeof p->error - 1); p->error[sizeof p->error - 1] = 0; texto = ""; }
    if (!m) return;
    p->va = NULL;
    m->rm_Result1 = rc;
    m->rm_Result2 = 0;
    // El texto lo tiene que hacer rexxsyslib: lo suelta quien preguntó.
    if (!rc && *texto && m->rm_Action & RXFF_RESULT && RexxSysBase) m->rm_Result2 = (LONG)CreateArgstring((char *)texto, strlen(texto));
    ReplyMsg((struct Message *)m);
}

void pacto_a_latin(const uint8_t *s, char *d, size_t n);  // en bibliotecas/sdl_puente.c

void pacto_puerto_contesta(PactoPuerto *p, int32_t rc, const uint8_t *texto) {
    char b[1100];
    pacto_a_latin(texto, b, sizeof b);
    contesta(p, rc, b);
}

const char *pacto_puerto_que(PactoPuerto *p) { return p->que8; }

static void pon_que(PactoPuerto *p, const char *q) {
    size_t n = strlen(q), k = 0;
    while (n && q[n - 1] == ' ') n--;
    if (n >= 2 && *q == q[n - 1] && (*q == '"' || *q == '\'')) { q++; n -= 2; }
    memcpy(p->que, q, n);
    p->que[n] = 0;
    for (q = p->que; *q; q++) {
        uint8_t c = (uint8_t)*q;
        if (c >= 0x80) { p->que8[k++] = (char)(0xC0 | c >> 6); c = 0x80 | (c & 0x3F); }
        p->que8[k++] = (char)c;
    }
    p->que8[k] = 0;
}

// Lo siguiente que piden, o 0: 1 abrir, 2 añadir, 3 seguir, 4 pausa, 5 parar, 6 siguiente, 7 anterior, 8 cómo está, 9 título,
// 10 fichero, 11 por dónde va, 12 enseñarse y 13 acabar. Hasta que no se conteste a una no se da otra.
int32_t pacto_puerto_pide(PactoPuerto *p) {
    static const char *const verbos[] = { "OPEN", "ADD", "PLAY", "PAUSE", "STOP", "NEXT", "PREV", "GETSTATE", "GETTITLE", "GETFILE", "GETPOS", "SHOW", "QUIT" };
    if (p->primeras) {
        char *l = p->primeras + p->va_por, *fin = strchr(l, '\n');
        int32_t cual = p->va_por ? 2 : 1;
        if (*l) {
            if (fin) *fin = 0;
            if (strlen(l) <= LARGA) pon_que(p, l); else pon_que(p, "");
            p->va_por += strlen(l) + (fin ? 1 : 0);
            return cual;
        }
        free(p->primeras);
        p->primeras = NULL;
    }
    while (puesto && !p->va) {
        struct RexxMsg *m = (struct RexxMsg *)GetMsg(p->p);
        const char *o, *q;
        size_t n = 0;
        int i;
        if (!m) return 0;
        if (!m->rm_Node.mn_Node.ln_Name || strcmp(m->rm_Node.mn_Node.ln_Name, "REXX")) { ReplyMsg((struct Message *)m); continue; }
        p->va = m;
        o = (const char *)m->rm_Args[0];
        if ((m->rm_Action & RXCODEMASK) != RXCOMM || !o) { contesta(p, 10, "eso no es una orden"); continue; }
        while (n <= LARGA && (uint8_t)o[n] >= 32 && ((uint8_t)o[n] < 127 || (uint8_t)o[n] >= 160)) n++;
        if (n > LARGA) { contesta(p, 10, "la orden es demasiado larga"); continue; }
        if (o[n]) { contesta(p, 10, "la orden lleva caracteres que no son texto"); continue; }
        while (*o == ' ') o++;
        if ((q = verbo(o, "VERSION"))) { contesta(p, 0, VERSION); continue; }
        if ((q = verbo(o, "GETERROR"))) { contesta(p, 0, p->error); continue; }
        if ((q = verbo(o, "HIDE"))) { contesta(p, 5, ""); continue; }       // aquí no se esconde en un icono
        for (i = 0; i < (int)(sizeof verbos / sizeof *verbos); i++) if ((q = verbo(o, verbos[i]))) { pon_que(p, q); return i + 1; }
        contesta(p, 10, "no conozco esa orden");
    }
    return 0;
}

#endif
