// El programa que se abre: Chipnotik, desde su icono, desde el Shell o soltando canciones en él.
//
//     Chipnotik [CARPETA] [CANCION ...]
//
// Abre Chipnotik (programa/chipnotik) con la carpeta de la música, y se acuerda de ella para la próxima vez. Sin carpeta, la última; y
// la primera vez, el cajón "Musica" que hay a su lado. El programa solo puede leer y escribir en su carpeta: si dentro se elige otra,
// acaba diciendo cuál ("carpeta:RUTA"), y aquí se apunta y se vuelve a abrir en ella. Solo hay una copia: si ya está abierto, le pasa
// las canciones por su puerto ARexx, o le pide que se ponga delante, y se va.
#define __USE_INLINE__
#include <dos/dos.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <exec/memory.h>
#include <exec/ports.h>
#include <intuition/intuition.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <rexx/storage.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <workbench/startup.h>
#include "version.h"

#ifdef __amigaos4__
struct Library *IntuitionBase;
struct IntuitionIFace *IIntuition;
#else
struct IntuitionBase *IntuitionBase;
#endif

// En AmigaOS 4 estas tienen otro nombre.
#ifdef __amigaos4__
#define SetCurrentDir_ SetCurrentDir
#define Delete_ Delete
#define ERRORES_A(f) SYS_Error, (ULONG)(f)
#else
#define ERRORES_A(f) NP_Error, (ULONG)(f), NP_CloseError, FALSE
#define SetCurrentDir_ CurrentDir
#define Delete_ DeleteFile
#endif

enum { RUTA = 1024, CANCIONES = 200 };
static const char version[] __attribute__((used)) = "$VER: Chipnotik " VERSION_AQUI " (" DIA_AQUI ")";
static char carpeta[RUTA], antes[RUTA], *cancion[CANCIONES];
static int canciones;
static BPTR programa;                                    // el cajón de este programa

// Lo que haya que decir, en una ventana: desde el icono no hay otro sitio. Da 1 si se pulsa el primer botón, y 0 si el último.
static LONG pregunta(const char *que, const char *botones) {
    struct EasyStruct e;
    ULONG a[1];
    LONG r = 0;
    memset(&e, 0, sizeof e);
    e.es_StructSize = sizeof e;
    e.es_Title = (STRPTR)"Chipnotik";
    e.es_TextFormat = (STRPTR)"%s";
    e.es_GadgetFormat = (STRPTR)botones;
    a[0] = (ULONG)que;
#ifdef __amigaos4__
    if (!(IntuitionBase = OpenLibrary("intuition.library", 39))) return 0;
    if ((IIntuition = (struct IntuitionIFace *)GetInterface(IntuitionBase, "main", 1, NULL))) { r = EasyRequestArgs(NULL, &e, NULL, a); DropInterface((struct Interface *)IIntuition); }
    CloseLibrary(IntuitionBase);
#else
    if (!(IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 39))) return 0;
    r = EasyRequestArgs(NULL, &e, NULL, a);
    CloseLibrary((struct Library *)IntuitionBase);
#endif
    return r;
}
static void di(const char *que) { pregunta(que, "Vale"); }

// Pide que no salga "pon el disco tal": si no está, falla y ya se dice.
static void sin_ventanas(bool si) {
    static APTR era;
#ifdef __amigaos4__
    if (si) era = SetProcWindow((APTR)-1); else SetProcWindow(era);
#else
    struct Process *p = (struct Process *)FindTask(NULL);
    if (si) { era = p->pr_WindowPtr; p->pr_WindowPtr = (APTR)-1; } else p->pr_WindowPtr = era;
#endif
}

// ¿Es un cajón? 1 sí, 0 es un fichero, -1 no está.
static int cajon(BPTR c) {
    int r = -1;
#ifdef __amigaos4__
    struct ExamineData *d = ExamineObjectTags(EX_LockInput, (ULONG)c, TAG_DONE);
    if (d) { r = EXD_IS_DIRECTORY(d); FreeDosObject(DOS_EXAMINEDATA, d); }
#else
    struct FileInfoBlock *f = AllocDosObject(DOS_FIB, NULL);
    if (f) { if (Examine(c, f)) r = f->fib_DirEntryType > 0; FreeDosObject(DOS_FIB, f); }
#endif
    return r;
}

// Apunta un cajón como carpeta de la música, o un fichero como canción que abrir. Con su nombre entero.
static bool toma(BPTR c) {
    char b[RUTA];
    int que = c ? cajon(c) : -1;
    if (que < 0 || !NameFromLock(c, b, sizeof b) || strchr(b, '\n')) return false;
    if (que) strcpy(carpeta, b);
    else if (canciones < CANCIONES && (cancion[canciones] = strdup(b))) canciones++;
    return true;
}

static bool toma_nombre(const char *n) {
    BPTR c = Lock(n, SHARED_LOCK);
    bool bien = toma(c);
    if (c) UnLock(c);
    return bien;
}

// --- el que ya está abierto ---

// Le manda una orden y espera a que conteste. Da el RC, o -1 si no hay nadie. No hace falta rexxsyslib: el mensaje se hace a mano.
static LONG manda(const char *orden) {
    struct RexxMsg *m;
    struct MsgPort *vuelta, *el;
    LONG rc = -1;
    if (!(vuelta = CreateMsgPort())) return -1;
    if ((m = AllocVec(sizeof *m, MEMF_PUBLIC | MEMF_CLEAR))) {
        m->rm_Node.mn_Node.ln_Type = NT_MESSAGE;
        m->rm_Node.mn_Node.ln_Name = (char *)"REXX";
        m->rm_Node.mn_ReplyPort = vuelta;
        m->rm_Node.mn_Length = sizeof *m;
        m->rm_Action = RXCOMM;
        m->rm_Args[0] = (STRPTR)orden;
        Forbid();
        if ((el = FindPort("CHIPNOTIK"))) PutMsg(el, (struct Message *)m);
        Permit();
        if (el) { WaitPort(vuelta); GetMsg(vuelta); rc = m->rm_Result1; }
        FreeVec(m);
    }
    DeleteMsgPort(vuelta);
    return rc;
}

static bool ya_esta(void) {
    int i;
    char *o;
    if (manda("VERSION") < 0) return false;
    if (!canciones) { manda("SHOW"); return true; }
    if (!(o = malloc(RUTA + 16))) return true;
    for (i = 0; i < canciones; i++) {
        snprintf(o, RUTA + 16, "%s \"%s\"", i ? "ADD" : "OPEN", cancion[i]);
        manda(o);
    }
    free(o);
    return true;
}

// --- la carpeta ---

static bool lee_linea(const char *donde, const char *empieza, char *a, size_t cabe) {
    char b[RUTA * 2 + 16];
    bool hay = false;
    size_t n = strlen(empieza);
    BPTR f = Open(donde, MODE_OLDFILE);
    if (!f) return false;
    while (FGets(f, b, sizeof b)) {
        size_t k = strcspn(b, "\r\n");
        if (!b[k]) k = 0;                                // sin acabar: no cabía
        b[k] = 0;
        if (k > n && !strncmp(b, empieza, n) && k - n < cabe) { strcpy(a, b + n); hay = true; }
    }
    Close(f);
    return hay;
}

static void apunta(void) {
    BPTR c, f;
    if ((c = CreateDir("ENVARC:Chipnotik"))) UnLock(c);  // (si ya está, no hace nada)
    if ((f = Open("ENVARC:Chipnotik/carpeta", MODE_NEWFILE))) { FPuts(f, carpeta); FPuts(f, "\n"); Close(f); }
}

// Lo que dice el programa va en UTF-8.
static void de_utf8(char *s) {
    char *d = s;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if ((c == 0xC2 || c == 0xC3) && ((unsigned char)*s & 0xC0) == 0x80) c = (unsigned char)((c & 3) << 6 | (*s++ & 0x3F));
        *d++ = (char)c;
    }
    *d = 0;
}

static bool hay_carpeta(const char *n) {
    BPTR c = Lock(n, SHARED_LOCK);
    bool si = c && cajon(c) == 1;
    if (c) UnLock(c);
    return si;
}

static bool primera_carpeta(void) {
    BPTR c, era = SetCurrentDir_(programa);
    bool bien = false;
    if ((c = CreateDir("Musica"))) { ChangeMode(CHANGE_LOCK, c, SHARED_LOCK); UnLock(c); }
    bien = toma_nombre("Musica");
    SetCurrentDir_(era);
    return bien;
}

// Le deja al programa las canciones que tiene que abrir, una por línea, en una variable que hereda.
static void deja_canciones(void) {
    size_t n = 0;
    int i;
    char *t = malloc(16384);
    if (!t) return;
    *t = 0;
    for (i = 0; i < canciones; i++) {
        size_t k = strlen(cancion[i]);
        if (n + k + 2 >= 16384) break;
        memcpy(t + n, cancion[i], k);
        n += k;
        t[n++] = '\n';
        t[n] = 0;
    }
    if (n) SetVar("CHIPNOTIK_ABRE", t, (LONG)n, GVF_LOCAL_ONLY); else DeleteVar("CHIPNOTIK_ABRE", GVF_LOCAL_ONLY);
    free(t);
    canciones = 0;                                       // solo la primera vez
}

// Abre el programa en su carpeta y espera a que acabe. Lo que dice va a `sale`.
static LONG abre(const char *orden, const char *sale) {
    LONG rc = -1;
    BPTR nada = Open("NIL:", MODE_OLDFILE), dice = Open(sale, MODE_NEWFILE), c = Lock(carpeta, SHARED_LOCK), era;
    if (nada && dice && c) {
        era = SetCurrentDir_(c);
        rc = SystemTags(orden, SYS_Input, (ULONG)nada, SYS_Output, (ULONG)dice, ERRORES_A(dice), NP_StackSize, 1048576, NP_Name, (ULONG)"Chipnotik", TAG_DONE);
        SetCurrentDir_(era);
    }
    if (c) UnLock(c);
    if (dice) Close(dice);
    if (nada) Close(nada);
    return rc;
}

static void junta(char *a, size_t cabe, const char *b) {
    size_t n = strlen(a), k = strlen(b);
    if (n + k < cabe) memcpy(a + n, b, k + 1);
}

int main(int argc, char **argv) {
    static char orden[RUTA + 64], sale[64], otra[RUTA * 2], queja[RUTA * 2 + 200];
    BPTR era = 0;
    int i, r = 0;
    sin_ventanas(true);
    if (argc == 0) {
        struct WBStartup *w = (struct WBStartup *)argv;
        programa = DupLock(w->sm_ArgList[0].wa_Lock);
        for (i = 1; i < w->sm_NumArgs; i++) {
            era = SetCurrentDir_(w->sm_ArgList[i].wa_Lock);
            toma_nombre((const char *)w->sm_ArgList[i].wa_Name);
            SetCurrentDir_(era);
        }
    } else {
        programa = Lock("PROGDIR:", SHARED_LOCK);
        for (i = 1; i < argc; i++) if (!toma_nombre(argv[i])) { printf("Chipnotik: no encuentro %s\n", argv[i]); r = 10; goto fin; }
    }
    if (ya_esta()) goto fin;
    if (!programa || !NameFromLock(programa, orden + 1, RUTA) || strchr(orden + 1, '"') || strchr(orden + 1, '*')) { di("No encuentro el caj\xF3n de Chipnotik."); r = 20; goto fin; }
    orden[0] = '"';
    AddPart(orden + 1, "programa/chipnotik", RUTA);
    if (!(era = Lock(orden + 1, SHARED_LOCK))) { di("Falta el caj\xF3n \"programa\", que va al lado de este icono."); r = 20; goto fin; }
    UnLock(era);
    junta(orden, sizeof orden, "\"");
    if (*carpeta) apunta();
    else if ((!lee_linea("ENVARC:Chipnotik/carpeta", "", carpeta, sizeof carpeta) || !hay_carpeta(carpeta)) && !primera_carpeta()) {
        di("No puedo crear el caj\xF3n \"Musica\" al lado de Chipnotik.\nC\xF3pialo a un disco donde se pueda escribir.");
        r = 20;
        goto fin;
    }
    snprintf(sale, sizeof sale, "T:chipnotik-%lx", (unsigned long)FindTask(NULL));
    for (;;) {
        LONG rc;
        r = 0;
        deja_canciones();
        rc = abre(orden, sale);
        if (rc == 0 && lee_linea(sale, "carpeta:", otra, sizeof otra)) {
            de_utf8(otra);
            if (hay_carpeta(otra) && strlen(otra) < sizeof carpeta) {
                strcpy(antes, carpeta);
                strcpy(carpeta, otra);
                apunta();
                continue;
            }
        }
        if (rc) {
            r = 10;
            // Un fallo del programa, con una canción casi siempre: no tiene que ver con el cajón de la música, y ese no se cambia solo.
            if (lee_linea(sale, "fallo en ejecuci\xC3\xB3n", otra, sizeof otra)) {
                LONG v;
                de_utf8(otra);
                snprintf(queja, sizeof queja, "Chipnotik ha fallado y se ha cerrado.\nSi te pasa con una canci\xF3n, no la abras y cu\xE9ntalo en\nhttps://github.com/FreeMEM/chipnotik-ppc/issues\n\nEl error: %.300s", otra);
                if (lee_linea(sale, "  --> ", otra, sizeof otra)) { de_utf8(otra); junta(queja, sizeof queja, "\n"); junta(queja, sizeof queja, otra); }
                *antes = 0;
                if (!(v = pregunta(queja, "Abrir otra vez|Abrir con el caj\xF3n \"Musica\"|Salir"))) break;
                if (v == 2 && primera_carpeta()) apunta();
                continue;
            }
            // Si no, es que no ha podido empezar en ese cajón. Por qué, es lo último que dijo.
            if (!lee_linea(sale, "main termin\xC3\xB3 con error: ", otra, sizeof otra) && !lee_linea(sale, "", otra, sizeof otra)) strcpy(otra, "no ha dicho por qu\xC3\xA9");
            de_utf8(otra);
            if (strstr(otra, "AHI")) {
                // El sonido tampoco tiene que ver con el cajón.
                snprintf(queja, sizeof queja, "Chipnotik no puede empezar: %s", otra);
                *antes = 0;
                if (pregunta(queja, "Probar otra vez|Salir")) continue;
                break;
            }
            snprintf(queja, sizeof queja, "Chipnotik ha fallado en este caj\xF3n:\n%s\n\nTiene que poder escribirse en \xE9l.\nEl error: %s", carpeta, otra);
            if (*antes) {
                // En la que se acaba de elegir no se abre: se vuelve a la de antes.
                di(queja);
                strcpy(carpeta, antes);
                *antes = 0;
                apunta();
                continue;
            }
            // Si la carpeta no vale, que no se quede apuntada: si no, no se abriría nunca más.
            strcpy(otra, carpeta);
            if (!primera_carpeta() || !strcmp(otra, carpeta)) di(queja);
            else if (pregunta(queja, "Abrir con el caj\xF3n \"Musica\"|Salir")) { apunta(); continue; }
            else apunta();
        }
        break;
    }
fin:
    if (*sale) Delete_(sale);
    if (programa) UnLock(programa);
    for (i = 0; i < CANCIONES && cancion[i]; i++) free(cancion[i]);
    sin_ventanas(false);
    return r;
}
