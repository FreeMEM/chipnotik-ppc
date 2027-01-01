// La red para bibliotecas/red.pacto, en el sitio de la de Chipnotik, que usa libcurl: se pide un fichero, y se pregunta de vez en
// cuando si ha llegado. Bajan dos procesos aparte, para que nada pare el sonido ni la ventana: uno para la web de Chipnotik y otro
// para el archivo de la música, al que se le pide despacio. Lo que hacen está en bibliotecas/descarga.c. Si el archivo contesta que se
// le pide demasiado, se le deja en paz un rato: bibliotecas/freno.c.
//
// También guarda la llave de la cuenta de la web, si este Chipnotik está conectado a una. Solo se manda a la web de Chipnotik.
#include "descarga.h"
#include "freno.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct PactoRed PactoRed;

const uint8_t *pacto_red_casa(void);
PactoRed *pacto_red_abre(void);
void pacto_red_cierra(PactoRed *r);
int32_t pacto_red_pide(PactoRed *r, const uint8_t *url, int64_t tope);
int32_t pacto_red_mira(PactoRed *r, int32_t i);
int64_t pacto_red_descansa(PactoRed *r, const uint8_t *url);
uint64_t SDL_GetTicks(void);                             // en bibliotecas/sdl_puente.c: no salta aunque cambie la hora
int64_t pacto_red_largo(PactoRed *r, int32_t i);
int32_t pacto_red_copia(PactoRed *r, int32_t i, int64_t de, uint8_t *a);
void pacto_red_suelta(PactoRed *r, int32_t i);
bool pacto_red_carpeta(const uint8_t *ruta);
bool pacto_sistema_escribe(const char *nombre, const char *d, size_t n);  // en bibliotecas/sistema_puente.c
const uint8_t *pacto_red_que(void);                      // cómo se llama este sistema al pedir el código de una cuenta
int32_t pacto_red_pide_mia(PactoRed *r, const uint8_t *ruta, int32_t con, bool manda, const uint8_t *cuerpo, int64_t tope);
bool pacto_red_hay_llave(PactoRed *r);
bool pacto_red_lee_llave(PactoRed *r);
bool pacto_red_pon_llave(PactoRed *r, const uint8_t *llave);
void pacto_red_olvida_llave(PactoRed *r);
bool pacto_red_pon_secreto(PactoRed *r, const uint8_t *secreto);
const char *pacto_red_motivo(void);                      // por qué ha fallado lo último, o "". Se olvida al leerlo

#if defined(__amigaos4__) || defined(__MORPHOS__)

#define __USE_INLINE__
#include <dos/dostags.h>
#include <exec/memory.h>
#include <exec/semaphores.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef __amigaos4__
#define DeleteFile(n) Delete(n)                          // así se llama allí
#endif

#define A_LA_VEZ 12
#define OBREROS 2
#define AVISO SIGBREAKF_CTRL_F
#define SIEMPRE "https://chipnotik.freemem.space"
#define PAUSA 25                                         // entre fichero y fichero del archivo, en cincuentavos de segundo

// A los demás se les dice dónde preguntar por este programa. La web de Chipnotik toma por robot a quien lleva una dirección ahí.
#ifdef __amigaos4__
#define PARA_OTROS "Chipnotik (AmigaOS 4; +" SIEMPRE ")"
#else
#define PARA_OTROS "Chipnotik (MorphOS; +" SIEMPRE ")"
#endif

enum { LIBRE = -1, EN_MARCHA, LLEGO, NO_ESTA, FALLO, NO_VALE, NIEGA, ESPERA };

typedef struct Peticion {
    char url[2600];
    char llave[LARGO_LLAVE + 1];                         // la suya: puede que el programa ya la haya olvidado
    char *cuerpo;                                        // lo que se manda, o NULL
    char sitio[LARGO_SITIO];                             // de quién es; vacío si es la web de Chipnotik
    Descarga d;
    int estado, obrero;
    uint32_t turno;                                      // se atienden por orden
    bool cogida;                                         // la tiene un proceso: hasta que la deje, no se toca
    bool sobra;                                          // ya no la quiere nadie
} Peticion;

typedef struct Obrero {
    Enlace e;                                            // lo primero: descarga.c lo busca en tc_UserData
    PactoRed *r;
    struct Task *el;
    int numero;
} Obrero;

struct PactoRed {
    struct SignalSemaphore cerrojo;                      // protege `p`, `turno`, `frenos` y `motivo`
    Frenos frenos;
    Peticion p[A_LA_VEZ];
    Obrero o[OBREROS];
    uint32_t turno;
    char llave[LARGO_LLAVE + 1], secreto[LARGO_LLAVE + 1];
    volatile bool acaba;
    struct Task *yo;
    BYTE respuesta;
};

static char motivo[160], motivo_leido[160];

const char *pacto_red_motivo(void) {
    Forbid();
    strcpy(motivo_leido, motivo);
    motivo[0] = 0;
    Permit();
    return motivo_leido;
}

// La web: la de siempre, u otra que diga la variable CHIPNOTIK_WEB. Sin cifrar, solo una de este ordenador, o del que lleva dentro
// al emulador (10.0.2.2), que es para probar.
static bool de_pruebas(const char *u) { return !strncmp(u, "http://127.0.0.1:", 17) || !strncmp(u, "http://10.0.2.2:", 16); }
static const char *casa(void) {
    static char c[200];
    if (!c[0]) {
        const char *e = getenv("CHIPNOTIK_WEB");
        size_t n = e ? strcspn(e, "\r\n") : 0;
        if (n && n < sizeof c) {
            memcpy(c, e, n);
            c[n] = 0;
            if (c[n - 1] == '/' || !descarga_vale(c, de_pruebas(c)) || strchr(c + 8, '/')) c[0] = 0;
        }
        if (!c[0]) strcpy(c, SIEMPRE);
    }
    return c;
}
const uint8_t *pacto_red_casa(void) { return (const uint8_t *)casa(); }

// Lo que solo hacía falta para pedir.
static void olvida_pedido(Peticion *p) {
    borra(p->llave, sizeof p->llave);
    if (p->cuerpo) FreeVec(p->cuerpo);
    p->cuerpo = NULL;
    p->d.llave = p->d.cuerpo = NULL;
}
static void suelta(Peticion *p) { olvida_pedido(p); descarga_suelta(&p->d); p->estado = LIBRE; }

static uint32_t ahora(void) { return (uint32_t)(SDL_GetTicks() / 1000); }

static void atiende(Obrero *o) {
    PactoRed *r = o->r;
    while (!r->acaba) {
        Peticion *p = NULL;
        int i, que;
        ObtainSemaphore(&r->cerrojo);
        for (i = 0; i < A_LA_VEZ; i++) {
            Peticion *q = &r->p[i];
            if (q->estado == EN_MARCHA && !q->cogida && q->obrero == o->numero && (!p || (int32_t)(q->turno - p->turno) < 0)) p = q;
        }
        if (p && *p->sitio && freno_falta(&r->frenos, p->sitio, ahora())) {
            // Lo ha dicho mientras esta esperaba su turno.
            olvida_pedido(p);
            p->estado = ESPERA;
            ReleaseSemaphore(&r->cerrojo);
            continue;
        }
        if (p) p->cogida = true;
        ReleaseSemaphore(&r->cerrojo);
        if (!p) { Wait(AVISO | SIGBREAKF_CTRL_C); continue; }
        que = descarga(&o->e, p->url, &p->d);
        ObtainSemaphore(&r->cerrojo);
        p->cogida = false;
        olvida_pedido(p);
        // Que la web de Chipnotik pida calma es un fallo como otro: el programa ya vuelve luego.
        if (!*p->sitio) { if (que == ESPERA) que = FALLO; }
        else if (que == ESPERA) freno_pon(&r->frenos, p->sitio, p->d.espera, ahora(), (uint32_t)SDL_GetTicks());
        else if (que != FALLO) freno_quita(&r->frenos, p->sitio, ahora());
        if (p->sobra) suelta(p);
        else {
            p->estado = que;
            if (que == FALLO) { Forbid(); strcpy(motivo, p->d.motivo); Permit(); }
        }
        ReleaseSemaphore(&r->cerrojo);
        // Al archivo de la música, con calma: es de todos.
        if (o->numero && !r->acaba) Delay(PAUSA);
    }
    enlace_cierra(&o->e);
}

static void proceso(void) {
    Obrero *o = FindTask(NULL)->tc_UserData;
    struct Task *yo = o->r->yo;
    ULONG avisa = 1UL << o->r->respuesta;
    atiende(o);
    // Hasta que haya acabado del todo no se le quita el turno: quien espera va a soltar la memoria, y quizá el programa.
    Forbid();
    o->el = NULL;
    Signal(yo, avisa);
}

static PactoRed *abierta;                                // la que hay, para cerrarla si el programa acaba de golpe
static void cierra_al_salir(void) { pacto_red_cierra(abierta); }

PactoRed *pacto_red_abre(void) {
    static bool apuntada;
    PactoRed *r;
    int i;
    if (abierta || !(r = AllocVec(sizeof *r, MEMF_PUBLIC | MEMF_CLEAR))) return NULL;
    InitSemaphore(&r->cerrojo);
    r->yo = FindTask(NULL);
    for (i = 0; i < A_LA_VEZ; i++) r->p[i].estado = LIBRE;
    if ((r->respuesta = AllocSignal(-1)) < 0) { FreeVec(r); return NULL; }
    if (!apuntada) { apuntada = true; atexit(cierra_al_salir); }
    abierta = r;
    for (i = 0; i < OBREROS; i++) {
        r->o[i].r = r;
        r->o[i].numero = i;
        r->o[i].el = (struct Task *)CreateNewProcTags(NP_Entry, (ULONG)proceso, NP_Name, (ULONG)"Chipnotik: red", NP_StackSize, 262144, NP_UserData, (ULONG)&r->o[i],
#ifdef __MORPHOS__
            NP_CodeType, CODETYPE_PPC,
#endif
            TAG_DONE);
        if (!r->o[i].el) { pacto_red_cierra(r); return NULL; }
    }
    return r;
}

void pacto_red_cierra(PactoRed *r) {
    int i;
    if (!r) return;
    ObtainSemaphore(&r->cerrojo);
    r->acaba = true;
    for (i = 0; i < A_LA_VEZ; i++) r->p[i].d.deja = true;
    ReleaseSemaphore(&r->cerrojo);
    // Con Ctrl-C, la red deja lo que esté esperando.
    for (i = 0; i < OBREROS; i++) for (;;) {
        bool sigue;
        Forbid();
        if ((sigue = r->o[i].el != NULL)) Signal(r->o[i].el, SIGBREAKF_CTRL_C | AVISO);
        Permit();
        if (!sigue) break;
        Delay(5);
    }
    for (i = 0; i < A_LA_VEZ; i++) suelta(&r->p[i]);
    borra(r->llave, sizeof r->llave);
    borra(r->secreto, sizeof r->secreto);
    FreeSignal(r->respuesta);
    if (abierta == r) abierta = NULL;
    FreeVec(r);
}

// Empieza una petición. `llave` y `cuerpo` pueden ser NULL; se copian.
static int32_t empieza(PactoRed *r, const char *u, int64_t tope, const char *llave, const char *cuerpo) {
    const char *c = casa();
    int32_t i, da = -1;
    size_t n = strlen(c);
    bool suya = !strncmp(u, c, n) && u[n] == '/', prueba = suya && de_pruebas(c);
    char *copia = NULL, sitio[LARGO_SITIO] = "";
#ifdef PRUEBA_FRENO
    prueba = de_pruebas(u);                              // (solo en pruebas/freno.c: el sitio de otro también es de mentira)
#endif
    if (strlen(u) >= sizeof r->p[0].url || !descarga_vale(u, prueba) || tope < 1 || tope > 0x7FFFFFFF) return -1;
    if ((llave || cuerpo) && !suya) return -1;
    if (!suya && !descarga_sitio(u, prueba, sitio, sizeof sitio)) return -1;
    if (cuerpo) {
        if (!(copia = AllocVec(strlen(cuerpo) + 1, MEMF_PUBLIC))) return -1;
        strcpy(copia, cuerpo);
    }
    ObtainSemaphore(&r->cerrojo);
    for (i = 0; i < A_LA_VEZ && da < 0; i++) {
        Peticion *p = &r->p[i];
        if (p->estado != LIBRE || p->cogida) continue;
        memset(p, 0, sizeof *p);
        strcpy(p->url, u);
        p->d.tope = (size_t)tope;
        p->d.sin_cifrar = prueba;
        if (llave) { strcpy(p->llave, llave); p->d.llave = p->llave; }
        p->d.cuerpo = p->cuerpo = copia;
        p->obrero = suya ? 0 : 1;
        p->turno = r->turno++;
        strcpy(p->sitio, sitio);
        if (!suya) p->d.quien = PARA_OTROS;
        p->estado = *sitio && freno_falta(&r->frenos, sitio, ahora()) ? ESPERA : EN_MARCHA;
        da = i;
    }
    ReleaseSemaphore(&r->cerrojo);
    if (da >= 0) Signal(r->o[r->p[da].obrero].el, AVISO);
    else if (copia) FreeVec(copia);
    return da;
}

// Empieza a bajar una dirección, de hasta `tope` bytes. Da su número, o -1 si no puede ser.
int32_t pacto_red_pide(PactoRed *r, const uint8_t *url, int64_t tope) { return empieza(r, (const char *)url, tope, NULL, NULL); }

// Pide algo a la web de Chipnotik en nombre de la cuenta: `ruta` empieza por "/api/escritorio/". `con` es 0 para nada, 1 para la
// llave si la hay, y 2 para el secreto. Con `manda`, se le envía `cuerpo`.
int32_t pacto_red_pide_mia(PactoRed *r, const uint8_t *ruta, int32_t con, bool manda, const uint8_t *cuerpo, int64_t tope) {
    char url[sizeof r->p[0].url];
    const char *t = (const char *)ruta, *c = casa(), *puntos = strstr(t, "..");
    const char *que = con == 1 ? r->llave : con == 2 ? r->secreto : "";
    if (strncmp(t, "/api/escritorio/", 16) || (puntos && puntos < t + strcspn(t, "?"))) return -1;
    if (strlen(c) + strlen(t) >= sizeof url || (manda && strlen((const char *)cuerpo) > 16384)) return -1;
    strcpy(url, c);
    strcat(url, t);
    return empieza(r, url, tope, *que ? que : NULL, manda ? (const char *)cuerpo : NULL);
}

const uint8_t *pacto_red_que(void) {
#ifdef __amigaos4__
    return (const uint8_t *)"amigaos4";
#else
    return (const uint8_t *)"morphos";
#endif
}

// --- la llave, guardada con las preferencias del sistema: ni en la carpeta de la música ni en la del programa, que se copian ---

// La de verdad es solo para la web de siempre. Con otra, de pruebas, la suya.
static const char *nombre_llave(void) { return strcmp(casa(), SIEMPRE) ? "cuenta-de-pruebas" : "cuenta"; }
static const char *sitio_llave(void) { return strcmp(casa(), SIEMPRE) ? "ENVARC:Chipnotik/cuenta-de-pruebas" : "ENVARC:Chipnotik/cuenta"; }

bool pacto_red_hay_llave(PactoRed *r) { return r->llave[0] != 0; }

// Lee la que haya guardada. Si no parece una llave, como si no estuviera.
bool pacto_red_lee_llave(PactoRed *r) {
    char b[LARGO_LLAVE + 3];
    LONG n;
    BPTR f = Open(sitio_llave(), MODE_OLDFILE);
    if (!f) return false;
    n = Read(f, b, sizeof b - 1);
    Close(f);
    b[n > 0 ? n : 0] = 0;
    b[strcspn(b, "\r\n")] = 0;
    if (llave_vale(b)) strcpy(r->llave, b);
    borra(b, sizeof b);
    return r->llave[0] != 0;
}

// La usa desde ya y la guarda para la próxima vez. Da falso si no la ha podido guardar: vale hasta que se cierre el programa.
bool pacto_red_pon_llave(PactoRed *r, const uint8_t *llave) {
    char b[LARGO_LLAVE + 2];
    bool bien;
    if (!llave_vale((const char *)llave)) return false;
    strcpy(r->llave, (const char *)llave);
    strcpy(b, r->llave);
    strcat(b, "\n");
    bien = pacto_sistema_escribe(nombre_llave(), b, strlen(b));
    borra(b, sizeof b);
    return bien;
}

void pacto_red_olvida_llave(PactoRed *r) {
    borra(r->llave, sizeof r->llave);
    DeleteFile(sitio_llave());
}

bool pacto_red_pon_secreto(PactoRed *r, const uint8_t *secreto) {
    borra(r->secreto, sizeof r->secreto);
    if (!llave_vale((const char *)secreto)) return false;
    strcpy(r->secreto, (const char *)secreto);
    return true;
}

void pacto_red_suelta(PactoRed *r, int32_t i) {
    Peticion *p;
    if (i < 0 || i >= A_LA_VEZ) return;
    p = &r->p[i];
    ObtainSemaphore(&r->cerrojo);
    if (p->cogida) p->sobra = p->d.deja = true;          // la suelta el proceso que la tiene
    else suelta(p);
    ReleaseSemaphore(&r->cerrojo);
}

// Cuántos segundos le quedan de descanso al sitio de esta dirección; 0, ninguno.
int64_t pacto_red_descansa(PactoRed *r, const uint8_t *url) {
    char s[LARGO_SITIO];
    uint32_t n;
    if (!descarga_sitio((const char *)url, true, s, sizeof s)) return 0;
    ObtainSemaphore(&r->cerrojo);
    n = freno_falta(&r->frenos, s, ahora());
    ReleaseSemaphore(&r->cerrojo);
    return n;
}

// Cómo va una: 0 en marcha, 1 ha llegado, 2 allí no está, 3 no se ha podido, 4 la llave ya no vale, 5 dice que no, 6 ese sitio descansa.
int32_t pacto_red_mira(PactoRed *r, int32_t i) {
    int32_t e;
    if (i < 0 || i >= A_LA_VEZ) return FALLO;
    ObtainSemaphore(&r->cerrojo);
    e = r->p[i].cogida && !r->p[i].sobra ? EN_MARCHA : r->p[i].estado;
    ReleaseSemaphore(&r->cerrojo);
    return e < 0 ? FALLO : e;
}

int64_t pacto_red_largo(PactoRed *r, int32_t i) { return i >= 0 && i < A_LA_VEZ && r->p[i].estado == LLEGO ? (int64_t)r->p[i].d.n : 0; }

// Copia a `a` lo que hay desde `de`, como mucho 4096 bytes. Da cuántos.
int32_t pacto_red_copia(PactoRed *r, int32_t i, int64_t de, uint8_t *a) {
    size_t n;
    if (de < 0 || de >= pacto_red_largo(r, i)) return 0;
    n = r->p[i].d.n - (size_t)de;
    if (n > 4096) n = 4096;
    memcpy(a, r->p[i].d.d + de, n);
    return (int32_t)n;
}

void pacto_a_latin(const uint8_t *s, char *d, size_t n);  // en bibliotecas/sdl_puente.c

// Crea una carpeta, si no está.
bool pacto_red_carpeta(const uint8_t *ruta) {
    char c[1024];
    struct stat s;
    BPTR cierre;
    pacto_a_latin(ruta, c, sizeof c);
    if (!stat(c, &s)) return S_ISDIR(s.st_mode);
    if (!(cierre = CreateDir(c))) return false;
    UnLock(cierre);
    return true;
}

#endif
