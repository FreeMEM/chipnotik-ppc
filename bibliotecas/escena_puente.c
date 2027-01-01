// Los vídeos, para bibliotecas/escena.pacto. En Linux los pone otro programa dentro de la ventana; aquí se abren fuera: los de la web,
// en el navegador que tenga puesto el sistema, y los de la carpeta, con el programa que diga su icono.
#include "descarga.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct PactoEscena PactoEscena;

PactoEscena *pacto_escena_abre(const uint8_t *raiz);
void pacto_escena_cierra(PactoEscena *e);
void pacto_escena_quita(PactoEscena *e);
bool pacto_escena_manda(PactoEscena *e, const uint8_t *orden);
bool pacto_escena_fuera(const uint8_t *que);
int32_t pacto_escena_ve(PactoEscena *e, const uint8_t *orden, const uint8_t *fuera);
int64_t pacto_escena_ocupa(const uint8_t *ruta);
int32_t pacto_escena_mira(PactoEscena *e, double *d);

#if defined(__amigaos4__) || defined(__MORPHOS__)

#define __USE_INLINE__
#include <dos/dos.h>
#include <dos/dostags.h>
#include <libraries/openurl.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/openurl.h>
#include <proto/wb.h>
#include <string.h>
#include <sys/stat.h>

struct PactoEscena { int nada; };
static PactoEscena una;                                  // no guarda nada: solo hay que dar algo

PactoEscena *pacto_escena_abre(const uint8_t *raiz) { (void)raiz; return &una; }
void pacto_escena_cierra(PactoEscena *e) { (void)e; }
void pacto_escena_quita(PactoEscena *e) { (void)e; }
bool pacto_escena_manda(PactoEscena *e, const uint8_t *orden) { (void)e; (void)orden; return false; }
int32_t pacto_escena_mira(PactoEscena *e, double *d) { (void)e; (void)d; return 0; }

void pacto_a_latin(const uint8_t *s, char *d, size_t n);  // en bibliotecas/sdl_puente.c

const uint8_t *pacto_red_casa(void);                     // en bibliotecas/red_puente.c

// Al navegador solo va una dirección de la web de Chipnotik, y con lo justo detrás.
static bool es_de_casa(const char *u) {
    const char *c = (const char *)pacto_red_casa();
    size_t n = strlen(c);
    return !strncmp(u, c, n) && strlen(u) <= 400 && pagina_vale(u + n);
}

#ifdef __amigaos4__
// El "URL:" del sistema: abrir un fichero con ese nombre lanza el navegador. Puede preguntar antes con cuál, y hasta que se contesta no
// vuelve: lo abre otro proceso, para que aquí siga la música. `u` ya se ha mirado: no lleva nada que signifique algo en un Shell.
static bool navega_url(const char *u) {
    char o[460] = "C:Type >NIL: \"URL:";
    struct DosList *l = LockDosList(LDF_DEVICES | LDF_READ);
    bool hay = FindDosEntry(l, "URL", LDF_DEVICES) != NULL;
    BPTR de, a;
    UnLockDosList(LDF_DEVICES | LDF_READ);
    if (!hay) return false;
    strcat(o, u);
    strcat(o, "\"");
    de = Open("NIL:", MODE_OLDFILE);
    a = Open("NIL:", MODE_NEWFILE);
    if (de && a && SystemTags(o, SYS_Input, de, SYS_Output, a, SYS_Asynch, TRUE, NP_Name, "Chipnotik: navegador", TAG_DONE) != -1) return true;
    if (de) Close(de);
    if (a) Close(a);
    return false;
}
#endif

static bool navega(const char *u) {
    bool bien = false;
    struct Library *OpenURLBase = OpenLibrary("openurl.library", 1);
#ifdef __amigaos4__
    struct OpenURLIFace *IOpenURL = OpenURLBase ? (struct OpenURLIFace *)GetInterface(OpenURLBase, "main", 1, NULL) : NULL;
    if (IOpenURL) { bien = URL_OpenA((STRPTR)u, NULL); DropInterface((struct Interface *)IOpenURL); }
    if (!bien) bien = navega_url(u);
#else
    if (OpenURLBase) bien = URL_OpenA((STRPTR)u, NULL);
#endif
    if (OpenURLBase) CloseLibrary(OpenURLBase);
    return bien;
}

// Abre una página de la web de Chipnotik, o un fichero o una carpeta de la música con lo que tenga puesto el escritorio.
bool pacto_escena_fuera(const uint8_t *que) {
    char r[1024];
    if (!strncmp((const char *)que, "http", 4)) return es_de_casa((const char *)que) && navega((const char *)que);
    pacto_a_latin(que, r, sizeof r);
    return OpenWorkbenchObjectA(r, NULL);
}

int32_t pacto_escena_ve(PactoEscena *e, const uint8_t *orden, const uint8_t *fuera) { (void)e; (void)orden; return pacto_escena_fuera(fuera) ? 2 : 0; }

// Lo que ocupa un fichero, o -1.
int64_t pacto_escena_ocupa(const uint8_t *ruta) {
    char r[1024];
    struct stat s;
    pacto_a_latin(ruta, r, sizeof r);
    return stat(r, &s) || !S_ISREG(s.st_mode) ? -1 : (int64_t)s.st_size;
}

#endif
