// Ventana, teclado, ratón y sonido de AmigaOS 4 y MorphOS, con las mismas funciones que el puente de SDL de Chipnotik: así su
// bibliotecas/sdl.pacto vale tal cual. Aquí no hay SDL, que en MorphOS habría que instalar aparte: la ventana es de Intuition
// y el sonido, de AHI, que están en los dos sistemas. Al construir, este fichero ocupa el sitio del de Chipnotik.
//
// No hay retrollamadas: el programa pregunta por los eventos y empuja el sonido a una cola, que vacía un proceso aparte.
#include <stdbool.h>
#include <stdint.h>

typedef struct PactoVentana PactoVentana;
typedef struct SDL_AudioStream SDL_AudioStream;

const char *SDL_GetError(void);
uint64_t SDL_GetTicks(void);
void SDL_Delay(uint32_t ms);
PactoVentana *pacto_sdl_abre(const uint8_t *titulo, int32_t an, int32_t al);
void pacto_sdl_cierra(PactoVentana *v);
void pacto_sdl_tamano(PactoVentana *v, int32_t *t);
bool pacto_sdl_titulo(PactoVentana *v, const uint8_t *t);
bool pacto_sdl_completa(PactoVentana *v, bool si);
bool pacto_sdl_se_ve(PactoVentana *v);
bool pacto_sdl_en_vela(PactoVentana *v, bool si);
bool pacto_sdl_ensena(PactoVentana *v, const uint32_t *px, uint64_t n, int32_t an, int32_t al);
void pacto_sdl_capa(PactoVentana *v, int32_t x, int32_t y, int32_t an, int32_t al);
bool pacto_sdl_capa_nueva(PactoVentana *v);
bool pacto_sdl_repite(PactoVentana *v);
void pacto_sdl_raton(PactoVentana *v, bool si);
int32_t pacto_sdl_evento(PactoVentana *v, int32_t ms, int32_t *d);
const char *pacto_sdl_soltado(PactoVentana *v);
void pacto_sdl_pide_carpeta(PactoVentana *v);
int32_t pacto_sdl_clase_soltado(PactoVentana *v);
int32_t pacto_sdl_guarda_soltado(PactoVentana *v, const uint8_t *carpeta, const uint8_t *destino, int64_t tope);
const char *pacto_sdl_senala(const uint8_t *ruta);
void pacto_sdl_asoma(void);
void pacto_sdl_minimo(int32_t an, int32_t al);           // lo que menos mide la ventana por dentro; antes de abrirla
void pacto_sdl_trozo(int32_t x, int32_t y, int32_t an, int32_t al);     // solo ha cambiado eso, y lo que digan otras llamadas; antes de enseñar
SDL_AudioStream *pacto_sdl_sonido(int32_t frecuencia, int32_t canales);
void pacto_sdl_calla(SDL_AudioStream *a);
bool pacto_sdl_pon(SDL_AudioStream *a, const int16_t *m, uint64_t n);
int32_t pacto_sdl_pendientes(SDL_AudioStream *a);
bool pacto_sdl_marcha(SDL_AudioStream *a, bool si);
bool SDL_SetAudioStreamGain(SDL_AudioStream *a, float g);
bool SDL_ClearAudioStream(SDL_AudioStream *a);
// Por qué unidad de AHI suena, y pasarse a otra. Para bibliotecas/sistema_puente.c
bool pacto_sdl_pon_unidad(int unidad);
int pacto_sdl_unidad(void);
int pacto_sistema_unidad(void);                          // la que se eligió la última vez

#if defined(__amigaos4__) || defined(__MORPHOS__)

#define __USE_INLINE__
#include <devices/ahi.h>
#include <devices/inputevent.h>
#include <devices/timer.h>
#include <dos/dostags.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <workbench/startup.h>
#include <workbench/workbench.h>
#include <libraries/asl.h>
#include <proto/asl.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/keymap.h>
#include <proto/timer.h>
#include <proto/wb.h>
#ifdef __MORPHOS__
#include <cybergraphx/cybergraphics.h>
#include <proto/cybergraphics.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *error = "";
const char *SDL_GetError(void) { return error; }

// --- las bibliotecas del sistema y el reloj, que se abren una vez y se cierran al salir ---

#ifdef __amigaos4__
typedef struct TimeRequest Reloj;
struct IntuitionIFace *IIntuition;
struct GraphicsIFace *IGraphics;
struct KeymapIFace *IKeymap;
struct WorkbenchIFace *IWorkbench;
struct TimerIFace *ITimer;
struct Library *IntuitionBase, *GfxBase, *KeymapBase, *WorkbenchBase;
struct Device *TimerBase;
#else
typedef struct timerequest Reloj;
struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
struct Library *KeymapBase, *WorkbenchBase, *CyberGfxBase;
#ifndef __TIMER_BASE_TYPE__
struct Library *TimerBase;
#endif
#endif

static struct MsgPort *reloj_puerto;
static Reloj *reloj;
static bool pidiendo;                                    // hay una espera encargada al reloj
static uint64_t arranque;

static uint64_t micros(void) {
    struct EClockVal e;
    uint64_t f = ReadEClock(&e), t = ((uint64_t)e.ev_hi << 32) | e.ev_lo;
    return t / f * 1000000 + t % f * 1000000 / f;
}

static PactoVentana *la_unica;                           // la que hay abierta

static void cierra_todo(void) {
    pacto_sdl_cierra(la_unica);                          // si el programa acaba de golpe, sigue ahí: sin dueño, pulsar en ella puede tirar la máquina
    if (reloj) {
        if (pidiendo) { AbortIO((struct IORequest *)reloj); WaitIO((struct IORequest *)reloj); }
#ifdef __amigaos4__
        if (ITimer) DropInterface((struct Interface *)ITimer);
#endif
        if (TimerBase) CloseDevice((struct IORequest *)reloj);
        DeleteIORequest((struct IORequest *)reloj);
    }
    if (reloj_puerto) DeleteMsgPort(reloj_puerto);
#ifdef __amigaos4__
    if (IWorkbench) DropInterface((struct Interface *)IWorkbench);
    if (IKeymap) DropInterface((struct Interface *)IKeymap);
    if (IGraphics) DropInterface((struct Interface *)IGraphics);
    if (IIntuition) DropInterface((struct Interface *)IIntuition);
#else
    if (CyberGfxBase) CloseLibrary(CyberGfxBase);
#endif
    if (WorkbenchBase) CloseLibrary(WorkbenchBase);
    if (KeymapBase) CloseLibrary(KeymapBase);
    if (GfxBase) CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
}

static bool prepara(void) {
    static int hecho;                                    // 0 sin mirar, 1 bien, 2 mal
    if (hecho) return hecho == 1;
    hecho = 2;
    error = "no se abren las bibliotecas del sistema";
    atexit(cierra_todo);
    IntuitionBase = (void *)OpenLibrary("intuition.library", 50);
    GfxBase = (void *)OpenLibrary("graphics.library", 50);
    KeymapBase = OpenLibrary("keymap.library", 37);
    WorkbenchBase = OpenLibrary("workbench.library", 37);
    if (!IntuitionBase || !GfxBase || !KeymapBase || !WorkbenchBase) return false;
#ifdef __amigaos4__
    IIntuition = (struct IntuitionIFace *)GetInterface(IntuitionBase, "main", 1, NULL);
    IGraphics = (struct GraphicsIFace *)GetInterface(GfxBase, "main", 1, NULL);
    IKeymap = (struct KeymapIFace *)GetInterface(KeymapBase, "main", 1, NULL);
    IWorkbench = (struct WorkbenchIFace *)GetInterface(WorkbenchBase, "main", 1, NULL);
    if (!IIntuition || !IGraphics || !IKeymap || !IWorkbench) return false;
#else
    if (!(CyberGfxBase = OpenLibrary("cybergraphics.library", 50))) return false;
#endif
    error = "no se abre timer.device";
    if (!(reloj_puerto = CreateMsgPort()) || !(reloj = (Reloj *)CreateIORequest(reloj_puerto, sizeof *reloj))) return false;
    if (OpenDevice("timer.device", UNIT_MICROHZ, (struct IORequest *)reloj, 0)) return false;
    TimerBase = (void *)((struct IORequest *)reloj)->io_Device;
#ifdef __amigaos4__
    if (!(ITimer = (struct TimerIFace *)GetInterface((struct Library *)TimerBase, "main", 1, NULL))) return false;
#endif
    arranque = micros();
    error = "";
    hecho = 1;
    return true;
}

uint64_t SDL_GetTicks(void) { return prepara() ? (micros() - arranque) / 1000 : 0; }

static void encarga_reloj(uint32_t ms) {
    ((struct IORequest *)reloj)->io_Command = TR_ADDREQUEST;
#ifdef __amigaos4__
    reloj->Time.Seconds = ms / 1000;
    reloj->Time.Microseconds = ms % 1000 * 1000;
#else
    reloj->tr_time.tv_secs = ms / 1000;
    reloj->tr_time.tv_micro = ms % 1000 * 1000;
#endif
    SetSignal(0, 1UL << reloj_puerto->mp_SigBit);
    SendIO((struct IORequest *)reloj);
    pidiendo = true;
}
static void quita_reloj(void) {
    if (!pidiendo) return;
    if (!CheckIO((struct IORequest *)reloj)) AbortIO((struct IORequest *)reloj);
    WaitIO((struct IORequest *)reloj);
    pidiendo = false;
}

void SDL_Delay(uint32_t ms) {
    if (!prepara()) return;
    encarga_reloj(ms);
    WaitIO((struct IORequest *)reloj);
    pidiendo = false;
}

// --- textos: aquí son de un byte por letra (ISO 8859-1), y en Pacto, UTF-8 ---

// De UTF-8, también para los demás puentes. Lo que no cabe sale como "?". `d` tiene sitio para `n`, con el cero.
void pacto_a_latin(const uint8_t *s, char *d, size_t n) {
    size_t k = 0;
    while (*s && k + 1 < n) {
        if (*s < 0x80) d[k++] = (char)*s++;
        else if ((*s & 0xFC) == 0xC0 && (s[1] & 0xC0) == 0x80) { d[k++] = (char)((*s & 3) << 6 | (s[1] & 0x3F)); s += 2; }
        else { d[k++] = '?'; s++; while ((*s & 0xC0) == 0x80) s++; }
    }
    d[k] = 0;
}

// Al revés. `d` tiene sitio para el doble de letras, con el cero.
static void a_utf8(const char *s, char *d) {
    for (; *s; s++) {
        uint8_t c = (uint8_t)*s;
        if (c >= 0x80) { *d++ = (char)(0xC0 | c >> 6); c = 0x80 | (c & 0x3F); }
        *d++ = (char)c;
    }
    *d = 0;
}

// --- la ventana ---

struct PactoVentana {
    struct Window *w;
    struct MsgPort *puerto;                              // donde llegan los iconos soltados
    struct AppWindow *app;
    bool completa;
    int32_t x, y, an, al;                                // cómo estaba antes de llenar la pantalla
    ULONG seg, mic;                                      // el clic de antes, para los dobles
    int32_t veces;
    bool dentro;                                         // el último clic ha sido dentro, no en el borde
    uint32_t *antes;                                     // lo último que se enseñó, para mandar solo lo que cambia. NULL si no hay memoria
    int32_t lleva[4];                                    // lo que medían el dibujo y la ventana entonces
    bool todo;                                           // hay que enseñarlo entero: la ventana es nueva, o algo la ha tapado
    char titulo[256];
    char soltado[1024];                                  // la ruta, como la escribe el sistema
    char soltado8[2048];                                 // y en UTF-8
};

static void acaba_dialogo(void);

static void cierra_w(PactoVentana *v) {
    if (v->app) RemoveAppWindow(v->app);
    if (v->w) CloseWindow(v->w);
    v->todo = true;
    v->app = NULL;
    v->w = NULL;
}

// Lo menos que puede medir la ventana por dentro. Lo dice chipnotik.pacto antes de abrirla.
static int32_t an_minimo = 320, al_minimo = 200;

void pacto_sdl_minimo(int32_t an, int32_t al) { an_minimo = an; al_minimo = al; }

static int32_t menor(int32_t a, int32_t b) { return a < b ? a : b; }

static bool abre_w(PactoVentana *v, int32_t an, int32_t al) {
    struct Screen *s = LockPubScreen(NULL);
    ULONG oye = IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_REFRESHWINDOW | IDCMP_ACTIVEWINDOW;
    if (!s) { error = "no hay pantalla pública"; return false; }
#ifdef __amigaos4__
    oye |= IDCMP_EXTENDEDMOUSE;
#endif
    if (v->completa) {
        v->w = OpenWindowTags(NULL, WA_PubScreen, (ULONG)s, WA_Left, 0, WA_Top, 0, WA_Width, s->Width, WA_Height, s->Height, WA_Borderless, TRUE,
            WA_Activate, TRUE, WA_ReportMouse, TRUE, WA_RMBTrap, TRUE, WA_SimpleRefresh, TRUE, WA_IDCMP, oye, TAG_DONE);
    } else {
        v->w = OpenWindowTags(NULL, WA_PubScreen, (ULONG)s, WA_Title, (ULONG)v->titulo, WA_InnerWidth, an, WA_InnerHeight, al, WA_AutoAdjust, TRUE,
            WA_Left, v->x, WA_Top, v->y, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE, WA_SizeGadget, TRUE, WA_SizeBBottom, TRUE,
            WA_MinWidth, menor(an_minimo, s->Width), WA_MinHeight, menor(al_minimo, s->Height), WA_MaxWidth, ~0, WA_MaxHeight, ~0,
            WA_Activate, TRUE, WA_ReportMouse, TRUE, WA_RMBTrap, TRUE, WA_SimpleRefresh, TRUE, WA_IDCMP, oye, TAG_DONE);
    }
    UnlockPubScreen(NULL, s);
    if (!v->w) { error = "no se abre la ventana"; return false; }
    // Lo que ocupan los bordes solo se sabe con la ventana abierta. En una pantalla pequeña no cabe tanto: entonces, lo que haya cabido.
    if (!v->completa) WindowLimits(v->w, menor(an_minimo + v->w->BorderLeft + v->w->BorderRight, v->w->Width),
        menor(al_minimo + v->w->BorderTop + v->w->BorderBottom, v->w->Height), 0, 0);
    if (v->puerto) v->app = AddAppWindow(0, 0, v->w, v->puerto, TAG_DONE);      // (sin escritorio no hay iconos que soltar)
    return true;
}

PactoVentana *pacto_sdl_abre(const uint8_t *titulo, int32_t an, int32_t al) {
    PactoVentana *v;
    if (!prepara()) return NULL;
    if (!(v = calloc(1, sizeof *v))) { error = "no queda memoria"; return NULL; }
    pacto_a_latin(titulo, v->titulo, sizeof v->titulo);
    v->x = 20; v->y = 30;
    v->puerto = CreateMsgPort();
    if (!abre_w(v, an, al)) { pacto_sdl_cierra(v); return NULL; }
    return la_unica = v;
}

void pacto_sdl_cierra(PactoVentana *v) {
    struct Message *m;
    if (!v) return;
    if (la_unica == v) la_unica = NULL;
    acaba_dialogo();
    cierra_w(v);
    if (v->puerto) {
        while ((m = GetMsg(v->puerto))) ReplyMsg(m);
        DeleteMsgPort(v->puerto);
    }
    free(v->antes);
    free(v);
}

void pacto_sdl_tamano(PactoVentana *v, int32_t *t) {
    struct Window *w = v->w;
    t[0] = w ? w->Width - w->BorderLeft - w->BorderRight : 0;
    t[1] = w ? w->Height - w->BorderTop - w->BorderBottom : 0;
}

bool pacto_sdl_titulo(PactoVentana *v, const uint8_t *t) {
    pacto_a_latin(t, v->titulo, sizeof v->titulo);
    if (v->w && !v->completa) SetWindowTitles(v->w, v->titulo, (STRPTR)~0UL);
    return true;
}

bool pacto_sdl_completa(PactoVentana *v, bool si) {
    int32_t t[2];
    if (si == v->completa) return true;
    pacto_sdl_tamano(v, t);
    if (si) { v->x = v->w->LeftEdge; v->y = v->w->TopEdge; v->an = t[0]; v->al = t[1]; }
    cierra_w(v);
    v->completa = si;
    if (abre_w(v, v->an, v->al)) return true;
    // No se ha podido: como estaba.
    v->completa = !si;
    abre_w(v, v->an, v->al);
    return false;
}

// Con otra pantalla delante, no se ve.
bool pacto_sdl_se_ve(PactoVentana *v) { return v->w && ((struct IntuitionBase *)IntuitionBase)->FirstScreen == v->w->WScreen; }

// Solo lo pide un vídeo, y aquí se ven en otro programa. Lo mismo con la capa, que es donde Linux los enseña, y con el ratón.
bool pacto_sdl_en_vela(PactoVentana *v, bool si) { (void)v; (void)si; return false; }
void pacto_sdl_capa(PactoVentana *v, int32_t x, int32_t y, int32_t an, int32_t al) { (void)v; (void)x; (void)y; (void)an; (void)al; }
bool pacto_sdl_capa_nueva(PactoVentana *v) { (void)v; return false; }
bool pacto_sdl_repite(PactoVentana *v) { (void)v; return false; }
void pacto_sdl_raton(PactoVentana *v, bool si) { (void)v; (void)si; }

// Pone la ventana delante de todo.
void pacto_sdl_asoma(void) {
    PactoVentana *v = la_unica;
    if (!v || !v->w) return;
    ScreenToFront(v->w->WScreen);
    WindowToFront(v->w);
    ActivateWindow(v->w);
}

// Un rectángulo del dibujo, a la ventana.
static void manda(PactoVentana *v, const uint32_t *px, int32_t an, int32_t x, int32_t y, int32_t ancho, int32_t alto) {
#ifdef __amigaos4__
    WritePixelArray((uint8 *)px, x, y, (uint32)an * 4, PIXF_A8R8G8B8, v->w->RPort, v->w->BorderLeft + x, v->w->BorderTop + y, ancho, alto);
#else
    WritePixelArray((APTR)px, x, y, (UWORD)(an * 4), v->w->RPort, v->w->BorderLeft + x, v->w->BorderTop + y, ancho, alto, RECTFMT_ARGB);
#endif
}

// Dónde hay que buscar cambios. Sin ninguno, en todo el dibujo.
enum { TROZOS = 64 };
static int32_t trozos[TROZOS][4], hay_trozos;

void pacto_sdl_trozo(int32_t x, int32_t y, int32_t an, int32_t al) {
    if (hay_trozos < TROZOS) { int32_t *t = trozos[hay_trozos]; t[0] = x; t[1] = y; t[2] = an; t[3] = al; }
    if (hay_trozos <= TROZOS) hay_trozos++;              // uno más de los que caben: entonces, en todo
}

// Lo que ha cambiado en ese rectángulo desde la vez anterior, por franjas. En una máquina de verdad, escribir en la tarjeta gráfica es lo
// más lento de todo.
static void manda_cambios(PactoVentana *v, const uint32_t *px, int32_t an, int32_t izq, int32_t arriba, int32_t ancho, int32_t alto) {
    enum { HUECO = 8 };                                  // filas iguales que no parten una franja: cada llamada también cuesta
    int32_t y, de = -1, hasta = 0, x0 = 0, x1 = 0;
    for (y = arriba; y < arriba + alto; y++) {
        const uint32_t *n = px + (size_t)y * an + izq;
        uint32_t *o = v->antes + (size_t)y * an + izq;
        int32_t i = 0, d = ancho;
        if (!memcmp(n, o, (size_t)ancho * 4)) {
            if (de >= 0 && y - hasta >= HUECO) { manda(v, px, an, izq + x0, de, x1 - x0, hasta - de); de = -1; }
            continue;
        }
        while (n[i] == o[i]) i++;
        while (n[d - 1] == o[d - 1]) d--;
        memcpy(o + i, n + i, (size_t)(d - i) * 4);
        if (de < 0) { de = y; x0 = i; x1 = d; }
        if (i < x0) x0 = i;
        if (d > x1) x1 = d;
        hasta = y + 1;
    }
    if (de >= 0) manda(v, px, an, izq + x0, de, x1 - x0, hasta - de);
}

bool pacto_sdl_ensena(PactoVentana *v, const uint32_t *px, uint64_t n, int32_t an, int32_t al) {
    int32_t t[2], *l = v->lleva, i, hay = hay_trozos;
    hay_trozos = 0;
    if (!v->w || an <= 0 || al <= 0 || an > 16000 || n < (uint64_t)an * (uint64_t)al) return false;
    // La ventana puede haber cambiado de tamaño entre medias.
    pacto_sdl_tamano(v, t);
    if (t[0] > an) t[0] = an;
    if (t[1] > al) t[1] = al;
    if (t[0] <= 0 || t[1] <= 0) return true;
    if (an != l[0] || al != l[1]) { free(v->antes); v->antes = malloc((size_t)an * al * 4); v->todo = true; }
    if (t[0] != l[2] || t[1] != l[3]) v->todo = true;
    l[0] = an; l[1] = al; l[2] = t[0]; l[3] = t[1];
    if (v->antes && !v->todo) {
        if (!hay || hay > TROZOS) manda_cambios(v, px, an, 0, 0, t[0], t[1]);
        else for (i = 0; i < hay; i++) {
            // (recortados a lo que se ve)
            int32_t *r = trozos[i], x0 = r[0] > 0 ? r[0] : 0, y0 = r[1] > 0 ? r[1] : 0, x1 = menor(r[0] + r[2], t[0]), y1 = menor(r[1] + r[3], t[1]);
            if (x0 < x1 && y0 < y1) manda_cambios(v, px, an, x0, y0, x1 - x0, y1 - y0);
        }
        return true;
    }
    manda(v, px, an, 0, 0, t[0], t[1]);
    if (v->antes) memcpy(v->antes, px, (size_t)an * al * 4);
    v->todo = false;
    return true;
}

// --- los eventos ---

// La tecla con los códigos de SDL: el número de Unicode, o el suyo con el bit 30. 0 si no es ninguna.
static int32_t tecla(UWORD c) {
    static const struct { uint8_t de; int32_t a; } fijas[] = {
        { 0x40, 32 }, { 0x41, 8 }, { 0x42, 9 }, { 0x43, 1073741912 }, { 0x44, 13 }, { 0x45, 27 }, { 0x46, 127 }, { 0x47, 1073741897 },
        { 0x48, 1073741899 }, { 0x49, 1073741902 }, { 0x4B, 1073741892 }, { 0x4C, 1073741906 }, { 0x4D, 1073741905 }, { 0x4E, 1073741903 },
        { 0x4F, 1073741904 }, { 0x6F, 1073741893 }, { 0x70, 1073741898 }, { 0x71, 1073741901 },
    };
    struct InputEvent e;
    char b[8];
    int i;
    for (i = 0; i < (int)(sizeof fijas / sizeof *fijas); i++) if (fijas[i].de == c) return fijas[i].a;
    if (c >= 0x50 && c <= 0x59) return 1073741882 + c - 0x50;
    memset(&e, 0, sizeof e);
    e.ie_Class = IECLASS_RAWKEY;
    e.ie_Code = c;                                       // sin Mayús ni Control: la letra pelada, como SDL
    return MapRawKey(&e, b, sizeof b, NULL) == 1 && (uint8_t)b[0] >= 32 ? (uint8_t)b[0] : 0;
}

static int32_t de_intuition(PactoVentana *v, struct IntuiMessage *m, int32_t *d) {
    int32_t x = m->MouseX - v->w->BorderLeft, y = m->MouseY - v->w->BorderTop, k, t[2];
    switch (m->Class) {
    case IDCMP_CLOSEWINDOW: return 1;
    case IDCMP_NEWSIZE: return 6;
    case IDCMP_REFRESHWINDOW:
        // Se da por repintada: quien recibe el evento vuelve a pintarla entera.
        BeginRefresh(v->w);
        EndRefresh(v->w, TRUE);
        v->todo = true;
        return 8;
    case IDCMP_MOUSEMOVE:
        d[0] = x; d[1] = y;
        return 4;
#ifdef __amigaos4__
    case IDCMP_EXTENDEDMOUSE:
        if (m->Code != IMSGCODE_INTUIWHEELDATA) return 0;
        d[0] = x; d[1] = y; d[2] = -((struct IntuiWheelData *)m->IAddress)->WheelY;
        return 5;
#endif
    case IDCMP_MOUSEBUTTONS:
        k = m->Code & ~IECODE_UP_PREFIX;
        d[0] = x; d[1] = y;
        d[2] = k == IECODE_LBUTTON ? 1 : k == IECODE_RBUTTON ? 3 : 2;
        d[3] = !(m->Code & IECODE_UP_PREFIX);
        // Un clic en el borde también llega: no es del programa, ni el soltar que le sigue.
        if (d[3]) {
            pacto_sdl_tamano(v, t);
            v->dentro = x >= 0 && y >= 0 && x < t[0] && y < t[1];
        }
        if (!v->dentro) return 0;
        if (d[3]) {
            v->veces = d[2] == 1 && DoubleClick(v->seg, v->mic, m->Seconds, m->Micros) ? v->veces + 1 : 1;
            v->seg = d[2] == 1 ? m->Seconds : 0; v->mic = m->Micros;
        }
        d[4] = v->veces;
        return 3;
    case IDCMP_RAWKEY:
        if (m->Code == 0x7A || m->Code == 0x7B) {        // la rueda, en MorphOS
            d[0] = x; d[1] = y; d[2] = m->Code == 0x7A ? 1 : -1;
            return 5;
        }
        if (m->Code & IECODE_UP_PREFIX || !(d[0] = tecla(m->Code))) return 0;
        d[1] = (m->Qualifier & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT) ? 1 : 0) | (m->Qualifier & IEQUALIFIER_CONTROL ? 64 : 0);
        d[2] = !!(m->Qualifier & IEQUALIFIER_REPEAT);
        return 2;
    default: return 0;
    }
}

// Un icono soltado: su ruta entera. Si son varios, el primero.
static bool de_icono(PactoVentana *v, struct AppMessage *m) {
    if (m->am_NumArgs < 1 || !NameFromLock(m->am_ArgList[0].wa_Lock, v->soltado, sizeof v->soltado)) return false;
    if (*m->am_ArgList[0].wa_Name && !AddPart(v->soltado, m->am_ArgList[0].wa_Name, sizeof v->soltado)) return false;
    a_utf8(v->soltado, v->soltado8);
    return true;
}

// Un cajón o un fichero, por su nombre entero, con el de su disco: "Work:M\xFAsica/tema.mod". Si no está, "".
static void nombre_entero(PactoVentana *v, const char *n) {
    BPTR c = Lock(n, SHARED_LOCK);
    v->soltado[0] = 0;
    if (c) {
        if (!NameFromLock(c, v->soltado, sizeof v->soltado)) v->soltado[0] = 0;
        UnLock(c);
    }
    a_utf8(v->soltado, v->soltado8);
}

// Lo mismo que si lo soltaran en la ventana, si quien lo da es otro programa por el puerto ARexx.
const char *pacto_sdl_senala(const uint8_t *ruta) {
    char r[1026];
    if (!la_unica) return "";
    pacto_a_latin(ruta, r, sizeof r);
    if (*r && strlen(r) < 1024) nombre_entero(la_unica, r); else la_unica->soltado[0] = la_unica->soltado8[0] = 0;
    return la_unica->soltado8;
}

// --- el diálogo de elegir una carpeta ---
//
// El de asl.library no vuelve hasta que la persona acaba: lo abre un proceso aparte, y la música sigue.

enum { SIN_ABRIR, ABIERTO, ELEGIDA, DEJADO, NO_HAY };
static struct {
    struct Task *yo;
    BYTE avisa;
    volatile int como;
    struct FileRequester *volatile pide;
    char carpeta[1024];                                  // con la que empieza, y luego la elegida
} dialogo = { NULL, -1, SIN_ABRIR, NULL, "" };

static void elige(void) {
    int como = NO_HAY;
    struct Library *AslBase = OpenLibrary("asl.library", 38);
#ifdef __amigaos4__
    struct AslIFace *IAsl = AslBase ? (struct AslIFace *)GetInterface(AslBase, "main", 1, NULL) : NULL;
    if (IAsl) {
#else
    if (AslBase) {
#endif
        struct FileRequester *f = AllocAslRequestTags(ASL_FileRequest, ASLFR_TitleText, (ULONG)"Elige la carpeta de tu m\xFAsica", ASLFR_DrawersOnly, TRUE,
            ASLFR_RejectIcons, TRUE, ASLFR_InitialDrawer, (ULONG)dialogo.carpeta, TAG_DONE);
        if (f) {
            dialogo.pide = f;
            como = DEJADO;
            if (AslRequest(f, NULL) && f->fr_Drawer && strlen(f->fr_Drawer) < sizeof dialogo.carpeta) {
                strcpy(dialogo.carpeta, f->fr_Drawer);
                como = ELEGIDA;
            }
            Forbid();
            dialogo.pide = NULL;
            Permit();
            FreeAslRequest(f);
        }
#ifdef __amigaos4__
        DropInterface((struct Interface *)IAsl);
    }
#else
    }
#endif
    if (AslBase) CloseLibrary(AslBase);
    // Desde aquí no se le quita el turno: el programa puede estar esperando para acabar.
    Forbid();
    dialogo.como = como;
    Signal(dialogo.yo, 1UL << dialogo.avisa);
}

void pacto_sdl_pide_carpeta(PactoVentana *v) {
    (void)v;
    if (dialogo.como != SIN_ABRIR) return;
    if (dialogo.avisa < 0) dialogo.avisa = AllocSignal(-1);
    dialogo.yo = FindTask(NULL);
    if (!NameFromLock(((struct Process *)FindTask(NULL))->pr_CurrentDir, dialogo.carpeta, sizeof dialogo.carpeta)) dialogo.carpeta[0] = 0;
    dialogo.como = ABIERTO;
    if (dialogo.avisa < 0 || !CreateNewProcTags(NP_Entry, (ULONG)elige, NP_Name, (ULONG)"Chipnotik: carpeta", NP_StackSize, 65536,
#ifdef __MORPHOS__
            NP_CodeType, CODETYPE_PPC,
#endif
            TAG_DONE)) dialogo.como = NO_HAY;
}

// Si se cierra el programa con el diálogo abierto, se cierra también: su código no puede quedarse sin él.
static void acaba_dialogo(void) {
    if (dialogo.como == ABIERTO) {
        struct Library *AslBase = OpenLibrary("asl.library", 45);
#ifdef __amigaos4__
        struct AslIFace *IAsl = AslBase ? (struct AslIFace *)GetInterface(AslBase, "main", 1, NULL) : NULL;
#endif
        while (dialogo.como == ABIERTO) {
            Forbid();
#ifdef __amigaos4__
            if (IAsl && dialogo.pide) AbortAslRequest(dialogo.pide);
#else
            if (AslBase && dialogo.pide) AbortAslRequest(dialogo.pide);
#endif
            Permit();
            Delay(5);
        }
#ifdef __amigaos4__
        if (IAsl) DropInterface((struct Interface *)IAsl);
#endif
        if (AslBase) CloseLibrary(AslBase);
    }
    if (dialogo.avisa >= 0) FreeSignal(dialogo.avisa);
    dialogo.avisa = -1;
    dialogo.como = SIN_ABRIR;
}

// Lo que ha pasado con él, como evento. La carpeta se da con el nombre de su disco: "Work:Música".
static int32_t del_dialogo(PactoVentana *v) {
    int como = dialogo.como;
    if (como != ELEGIDA && como != DEJADO && como != NO_HAY) return 0;
    dialogo.como = SIN_ABRIR;
    if (como != ELEGIDA) return como == NO_HAY ? 10 : 8;
    nombre_entero(v, dialogo.carpeta);
    return 9;
}

// El siguiente evento, con los mismos números que en el puente de SDL. Espera como mucho `ms`.
unsigned long pacto_otra_senal;                          // la del puerto ARexx (arexx_puente.c): deja de esperar, y ya lo mira él

int32_t pacto_sdl_evento(PactoVentana *v, int32_t ms, int32_t *d) {
    int32_t r = 0;
    bool fin = ms <= 0;
    if (ms > 0) encarga_reloj(ms);
    for (;;) {
        struct IntuiMessage *m;
        struct AppMessage *p;
        ULONG oye, llega;
        while (!r && v->w && (m = (struct IntuiMessage *)GetMsg(v->w->UserPort))) { r = de_intuition(v, m, d); ReplyMsg((struct Message *)m); }
        if (!r && v->puerto && (p = (struct AppMessage *)GetMsg(v->puerto))) { if (de_icono(v, p)) r = 7; ReplyMsg((struct Message *)p); }
        if (!r) r = del_dialogo(v);
        if (r || fin) break;
        oye = SIGBREAKF_CTRL_C | 1UL << reloj_puerto->mp_SigBit | (v->w ? 1UL << v->w->UserPort->mp_SigBit : 0) | (v->puerto ? 1UL << v->puerto->mp_SigBit : 0) | (dialogo.avisa >= 0 ? 1UL << dialogo.avisa : 0) | pacto_otra_senal;
        llega = Wait(oye);
        if (llega & SIGBREAKF_CTRL_C) { r = 1; break; }
        if (llega & pacto_otra_senal || CheckIO((struct IORequest *)reloj)) fin = true;
    }
    if (ms > 0) quita_reloj();
    if (!r && (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C)) r = 1;
    return r;
}

const char *pacto_sdl_soltado(PactoVentana *v) { return v->soltado8; }

// ¿Se puede escribir en el disco de esa carpeta?
static bool de_solo_leer(const char *ruta) {
    BPTR c = Lock(ruta, SHARED_LOCK);
    bool si = false;
    if (!c) return false;
#ifdef __amigaos4__
    {
        struct InfoData *d = AllocDosObject(DOS_INFODATA, NULL);
        if (d) { si = GetDiskInfoTags(GDI_LockInput, (ULONG)c, GDI_InfoData, (ULONG)d, TAG_DONE) && d->id_DiskState == ID_DISKSTATE_WRITE_PROTECTED; FreeDosObject(DOS_INFODATA, d); }
    }
#else
    {
        struct InfoData d __attribute__((aligned(16)));
        si = Info(c, &d) && d.id_DiskState == ID_WRITE_PROTECTED;
    }
#endif
    UnLock(c);
    return si;
}

int32_t pacto_sdl_clase_soltado(PactoVentana *v) {
    struct stat s;
    size_t n = strlen(v->soltado);
    if (!n || stat(v->soltado, &s)) return 0;
    if (S_ISREG(s.st_mode)) return 1;
    if (!S_ISDIR(s.st_mode)) return 0;
    if (v->soltado[n - 1] == ':') return 4;              // un disco entero
    return de_solo_leer(v->soltado) ? 3 : 2;
}

static bool iguales(FILE *a, FILE *b) {
    static char x[32768], y[32768];
    for (;;) {
        size_t n = fread(x, 1, sizeof x, a), m = fread(y, 1, sizeof y, b);
        if (n != m || memcmp(x, y, n) || ferror(a) || ferror(b)) return false;
        if (!n) return true;
    }
}

// Copia el último fichero soltado, y solo ese, a `destino`. Los mismos números que en el puente de SDL.
int32_t pacto_sdl_guarda_soltado(PactoVentana *v, const uint8_t *carpeta, const uint8_t *destino, int64_t tope) {
    static char b[32768];
    char c[1024], f[1024];
    struct stat s;
    FILE *de, *a;
    BPTR cierre;
    size_t n;
    int32_t r = 4;
    pacto_a_latin(carpeta, c, sizeof c);
    pacto_a_latin(destino, f, sizeof f);
    if (stat(v->soltado, &s) || !S_ISREG(s.st_mode)) return 4;
    if (s.st_size > tope) return 3;
    if (!(de = fopen(v->soltado, "rb"))) return 4;
    if (stat(c, &s) && (cierre = CreateDir(c))) UnLock(cierre);
    if (!stat(f, &s)) {
        // (no hay forma de crear un fichero solo si falta: entre mirar y abrir cabe otro programa)
        if ((a = fopen(f, "rb"))) { r = iguales(de, a) ? 1 : 2; fclose(a); } else r = 2;
    } else if ((a = fopen(f, "wb"))) {
        bool bien = true;
        while (bien && (n = fread(b, 1, sizeof b, de))) bien = fwrite(b, 1, n, a) == n;
        if (ferror(de) || fclose(a)) bien = false;
        if (bien) r = 0; else remove(f);
    }
    fclose(de);
    return r;
}

// --- el sonido ---
//
// Lo lleva un proceso aparte, que alimenta a AHI desde una cola: si el programa tarda en pintar o en leer un fichero, el
// sonido sigue mientras quede cola. AHI admite dos encargos, uno sonando y otro esperando; con más, la cadena se rompe. Ese
// proceso solo llama al sistema, nunca a la biblioteca de C.

#define TROZO 2048                                       // instantes por encargo: 43 ms a 48000 Hz. AHI mezcla cada 20
#define CABEN (1u << 18)                                 // muestras en la cola: 2,7 s en estéreo. Potencia de dos
#define AVISO SIGBREAKF_CTRL_F                           // al proceso: hay algo nuevo

struct SDL_AudioStream {
    struct SignalSemaphore cerrojo;                      // protege todo lo de abajo
    int16_t *cola;                                       // da la vuelta
    uint32_t escrito, tomado, sonado;                    // muestras puestas, encargadas y ya oídas. Dan la vuelta solas
    uint64_t desde;                                      // cuándo empezó el encargo que suena, en microsegundos
    uint32_t suena;                                      // sus muestras, o 0 si no suena ninguno
    float gana;
    bool marcha, corta, tira, acaba;                     // lo que se le pide: sonar, soltar lo encargado, vaciar y salir
    bool cambia;                                         // y pasarse a la unidad `pedida`
    int unidad, pedida;                                  // la de AHI que suena, y la que se quiere
    bool abierto;                                        // el proceso tiene AHI abierto
    int32_t frecuencia, canales;
    struct Task *el, *yo;                                // el proceso y quien lo ha creado
    BYTE respuesta;                                      // la señal con la que contesta
};

typedef struct Encargo { struct AHIRequest *pide; int16_t *lleva; uint32_t n; } Encargo;

static void pon_encargo(SDL_AudioStream *a, Encargo *e, uint32_t n, Encargo *antes) {
    struct AHIRequest *q = e->pide;
    q->ahir_Std.io_Message.mn_Node.ln_Pri = 0;
    q->ahir_Std.io_Command = CMD_WRITE;
    q->ahir_Std.io_Data = e->lleva;
    q->ahir_Std.io_Length = n * sizeof(int16_t);
    q->ahir_Std.io_Offset = 0;
    q->ahir_Frequency = a->frecuencia;
    q->ahir_Type = a->canales == 1 ? AHIST_M16S : AHIST_S16S;
    q->ahir_Volume = 0x10000;
    q->ahir_Position = 0x8000;
    q->ahir_Link = antes ? antes->pide : NULL;
    SendIO((struct IORequest *)q);
}

static void encarga(SDL_AudioStream *a, Encargo *e, Encargo *antes) {
    uint32_t n = a->escrito - a->tomado, i;
    if (n > (uint32_t)(TROZO * a->canales)) n = TROZO * a->canales;
    for (i = 0; i < n; i++) {
        float x = a->cola[(a->tomado + i) & (CABEN - 1)] * a->gana;
        e->lleva[i] = x > 32767.0f ? 32767 : x < -32768.0f ? -32768 : (int16_t)x;
    }
    a->tomado += n;
    e->n = n;
    pon_encargo(a, e, n, antes);
    if (!antes) { a->desde = micros(); a->suena = n; }
}

// ¿Suena? Una unidad con un modo que no está, o sin sus auriculares, se deja abrir y falla luego, al mandarle algo. Se le manda un
// poco de silencio, y se le da un segundo.
static bool suena_unidad(SDL_AudioStream *a, Encargo *e) {
    struct AHIRequest *q = e->pide;
    uint32_t i;
    for (i = 0; i < 512; i++) e->lleva[i] = 0;
    pon_encargo(a, e, 512, NULL);
    for (i = 0; i < 50 && !CheckIO((struct IORequest *)q); i++) Delay(1);
    if (i == 50) AbortIO((struct IORequest *)q);
    return !WaitIO((struct IORequest *)q);
}

// Abre AHI con esa unidad para los dos encargos.
static bool abre_unidad(Encargo *e, int unidad) {
    e[0].pide->ahir_Version = 4;
    if (OpenDevice(AHINAME, (ULONG)unidad, (struct IORequest *)e[0].pide, 0)) return false;
    e[1].pide->ahir_Std.io_Device = e[0].pide->ahir_Std.io_Device;
    e[1].pide->ahir_Std.io_Unit = e[0].pide->ahir_Std.io_Unit;
    e[1].pide->ahir_Version = 4;
    return true;
}

// Lo mismo, pero solo si suena.
static bool abre_y_suena(SDL_AudioStream *a, Encargo *e, int unidad) {
    if (!abre_unidad(e, unidad)) return false;
    if (suena_unidad(a, e)) return true;
    CloseDevice((struct IORequest *)e[0].pide);
    return false;
}

// Se pasa a la unidad `pedida`, sin nada encargado. Primero se cierra la que hay: las dos pueden ser de la misma tarjeta. Si la otra no
// se abre, vuelve a esta o, si tampoco, a la de siempre. Sin ninguna no suena, pero se puede elegir otra.
static void cambia_unidad(SDL_AudioStream *a, Encargo *e) {
    int antes = a->unidad;
    if (a->abierto && a->pedida == antes) return;
    if (a->abierto) CloseDevice((struct IORequest *)e[0].pide);
    a->abierto = abre_y_suena(a, e, a->unidad = a->pedida) || abre_unidad(e, a->unidad = antes) || abre_unidad(e, a->unidad = AHI_DEFAULT_UNIT);
}

static void alimenta(SDL_AudioStream *a) {
    struct MsgPort *p = CreateMsgPort();
    Encargo e[2] = { { NULL, NULL, 0 }, { NULL, NULL, 0 } };
    int primero = 0, fuera = 0, i;
    bool abierto = false, acaba = false;                 // (`abierto`, al empezar)
    if (p) for (i = 0; i < 2; i++) {
        e[i].pide = (struct AHIRequest *)CreateIORequest(p, sizeof(struct AHIRequest));
        e[i].lleva = AllocVec(TROZO * 2 * sizeof(int16_t), MEMF_PUBLIC);
    }
    if (p && e[0].pide && e[1].pide && e[0].lleva && e[1].lleva) {
        // La elegida la última vez y, si no suena, la de siempre. A esa no se le pide que suene ya: puede tenerla otro programa. Si ni
        // se abre, la primera que suene de las demás: sin sonido el programa no arranca, y no se podría elegir otra.
        abierto = (a->pedida != AHI_DEFAULT_UNIT && abre_y_suena(a, e, a->unidad = a->pedida)) || abre_unidad(e, a->unidad = AHI_DEFAULT_UNIT);
        for (i = 1; i < 4 && !abierto; i++) abierto = abre_y_suena(a, e, a->unidad = i);
    }
    // Si no se abre, contesta al acabar: dos avisos seguidos podrían llegar como uno.
    a->abierto = abierto;
    if (abierto) Signal(a->yo, 1UL << a->respuesta);
    while (abierto && !acaba) {
        bool contesta;
        int mudos = 0;                                   // encargos que han fallado
        Wait(AVISO | 1UL << p->mp_SigBit);
        ObtainSemaphore(&a->cerrojo);
        while (fuera && CheckIO((struct IORequest *)e[primero].pide)) {
            // Si falla sin sonar (unos auriculares que se han ido), la canción sigue a su paso, callada, y no de golpe.
            if (WaitIO((struct IORequest *)e[primero].pide) && (micros() - a->desde) * a->frecuencia / 1000000 * a->canales < e[primero].n / 2) mudos++;
            a->sonado += e[primero].n;
            primero ^= 1;
            fuera--;
            a->desde = micros();
            a->suena = fuera ? e[primero].n : 0;
        }
        if ((contesta = a->corta)) {
            // Lo encargado vuelve a la cola, salvo lo que ya se ha oído del que sonaba.
            if (fuera) {
                uint64_t van = (micros() - a->desde) * a->frecuencia / 1000000;
                a->sonado += van * a->canales < a->suena ? (uint32_t)van * a->canales : a->suena;
            }
            while (fuera) {
                struct IORequest *q = (struct IORequest *)e[primero ^ --fuera].pide;
                AbortIO(q);
                WaitIO(q);
            }
            a->tomado = a->sonado;
            a->suena = 0;
            if (a->tira) a->escrito = a->tomado = a->sonado;
            if (a->cambia) cambia_unidad(a, e);
            a->corta = a->tira = a->cambia = false;
            acaba = a->acaba;
        }
        while (!acaba && a->abierto && a->marcha && fuera < 2 && a->escrito != a->tomado) {
            encarga(a, &e[primero ^ fuera], fuera ? &e[primero] : NULL);
            fuera++;
        }
        ReleaseSemaphore(&a->cerrojo);
        if (contesta && !acaba) Signal(a->yo, 1UL << a->respuesta);
        if (mudos && !acaba) Delay(mudos * TROZO * 50 / a->frecuencia + 1);
    }
    if (a->abierto) CloseDevice((struct IORequest *)e[0].pide);
    for (i = 0; i < 2; i++) {
        if (e[i].pide) DeleteIORequest((struct IORequest *)e[i].pide);
        if (e[i].lleva) FreeVec(e[i].lleva);
    }
    if (p) DeleteMsgPort(p);
}

static SDL_AudioStream *sonando;                         // la salida abierta, si hay alguna

static void proceso(void) {
    SDL_AudioStream *a = sonando;
    alimenta(a);
    // Desde aquí no se le quita el turno hasta que haya acabado del todo: quien espera va a soltar la memoria, y quizá el programa.
    Forbid();
    a->el = NULL;
    Signal(a->yo, 1UL << a->respuesta);
}

// Pide que suelte lo encargado, y espera a que lo haga.
static void corta(SDL_AudioStream *a, bool marcha, bool tira, bool acaba) {
    ObtainSemaphore(&a->cerrojo);
    a->marcha = marcha; a->tira = tira; a->acaba = acaba;
    a->corta = true;
    ReleaseSemaphore(&a->cerrojo);
    Signal(a->el, AVISO);
    Wait(1UL << a->respuesta);
}

static void calla_al_salir(void) { pacto_sdl_calla(sonando); }

SDL_AudioStream *pacto_sdl_sonido(int32_t frecuencia, int32_t canales) {
    static bool apuntado;
    SDL_AudioStream *a;
    if (!prepara()) return NULL;
    if (sonando || canales < 1 || canales > 2) { error = "solo una salida de sonido, de uno o dos canales"; return NULL; }
    if (!(a = AllocVec(sizeof *a, MEMF_PUBLIC | MEMF_CLEAR))) { error = "no queda memoria"; return NULL; }
    a->frecuencia = frecuencia; a->canales = canales; a->gana = 1.0f;
    a->pedida = pacto_sistema_unidad();
    a->yo = FindTask(NULL);
    InitSemaphore(&a->cerrojo);
    error = "no queda memoria para el sonido";
    a->respuesta = AllocSignal(-1);
    if (a->respuesta < 0 || !(a->cola = AllocVec(CABEN * sizeof *a->cola, MEMF_PUBLIC))) goto mal;
    // Si el programa acaba de golpe, el proceso no se puede quedar sin él.
    if (!apuntado) { apuntado = true; atexit(calla_al_salir); }
    sonando = a;
    a->el = (struct Task *)CreateNewProcTags(NP_Entry, (ULONG)proceso, NP_Name, (ULONG)"Chipnotik: sonido", NP_Priority, 15, NP_StackSize, 65536,
#ifdef __MORPHOS__
        NP_CodeType, CODETYPE_PPC,
#endif
        TAG_DONE);
    if (!a->el) goto mal;
    Wait(1UL << a->respuesta);
    if (!a->abierto) {
        error = "no se abre el sonido: mira las preferencias de AHI";
        goto mal;
    }
    error = "";
    return a;
mal:
    a->el = NULL;
    pacto_sdl_calla(a);
    return NULL;
}

void pacto_sdl_calla(SDL_AudioStream *a) {
    if (!a) return;
    if (a->el) corta(a, false, true, true);
    if (a->respuesta >= 0) FreeSignal(a->respuesta);
    if (a->cola) FreeVec(a->cola);
    if (sonando == a) sonando = NULL;
    FreeVec(a);
}

bool pacto_sdl_pon(SDL_AudioStream *a, const int16_t *m, uint64_t n) {
    uint32_t i;
    bool cabe;
    ObtainSemaphore(&a->cerrojo);
    if ((cabe = n <= CABEN - (a->escrito - a->sonado))) {
        for (i = 0; i < n; i++) a->cola[(a->escrito + i) & (CABEN - 1)] = m[i];
        a->escrito += (uint32_t)n;
    }
    ReleaseSemaphore(&a->cerrojo);
    if (cabe) Signal(a->el, AVISO); else error = "la cola del sonido está llena";
    return cabe;
}

int32_t pacto_sdl_pendientes(SDL_AudioStream *a) {
    uint64_t van;
    int32_t n;
    ObtainSemaphore(&a->cerrojo);
    // Lo que ya se ha oído del encargo que suena, según el reloj.
    van = a->suena ? (micros() - a->desde) * a->frecuencia / 1000000 * a->canales : 0;
    n = (int32_t)(a->escrito - a->sonado - (van < a->suena ? (uint32_t)van : a->suena));
    ReleaseSemaphore(&a->cerrojo);
    return n;
}

bool pacto_sdl_marcha(SDL_AudioStream *a, bool si) {
    if (!si) { corta(a, false, false, false); return true; }
    ObtainSemaphore(&a->cerrojo);
    a->marcha = true;
    ReleaseSemaphore(&a->cerrojo);
    Signal(a->el, AVISO);
    return true;
}

int pacto_sdl_unidad(void) { return sonando && sonando->abierto ? sonando->unidad : -1; }

// Lo que hay en la cola no se pierde: sigue por la otra. Da falso si no se ha podido.
bool pacto_sdl_pon_unidad(int unidad) {
    SDL_AudioStream *a = sonando;
    if (!a || !a->el) return false;
    a->pedida = unidad;
    a->cambia = true;
    corta(a, a->marcha, false, false);
    return a->abierto && a->unidad == unidad;
}

bool SDL_SetAudioStreamGain(SDL_AudioStream *a, float g) {
    if (!(g >= 0.0f)) return false;
    a->gana = g;                                         // desde el siguiente encargo
    return true;
}

bool SDL_ClearAudioStream(SDL_AudioStream *a) {
    corta(a, a->marcha, true, false);
    return true;
}

#endif
