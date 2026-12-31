// Manda órdenes al puerto ARexx de Chipnotik y enseña lo que contesta, para probarlo donde no hay ARexx y con órdenes estropeadas.
//
//     arexx ORDEN            una orden
//     arexx MAL [DE HASTA]   muchas malas: larguísimas, con caracteres raros, vacías, con ficheros que no son. Dice cuántas dan 10
//     arexx TODAS FICHERO DE HASTA SEGUNDOS    abre esas líneas de una lista de canciones, y deja sonar cada una un rato
//     arexx AZAR CUÁNTAS SEMILLA    cuántas órdenes al azar no dan 10
#define __USE_INLINE__
#include <exec/memory.h>
#include <exec/ports.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/rexxsyslib.h>
#include <rexx/storage.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Library *RexxSysBase;
#ifdef __amigaos4__
struct RexxSysIFace *IRexxSys;
#endif
static char texto[2000];

static LONG manda(const char *orden, ULONG accion) {
    struct RexxMsg *m;
    struct MsgPort *vuelta = CreateMsgPort(), *el;
    LONG rc = -1;
    *texto = 0;
    if (!vuelta || !(m = AllocVec(sizeof *m, MEMF_PUBLIC | MEMF_CLEAR))) return -1;
    m->rm_Node.mn_Node.ln_Type = NT_MESSAGE;
    m->rm_Node.mn_Node.ln_Name = (char *)"REXX";
    m->rm_Node.mn_ReplyPort = vuelta;
    m->rm_Node.mn_Length = sizeof *m;
    m->rm_Action = accion;
    m->rm_Args[0] = (STRPTR)orden;
    Forbid();
    if ((el = FindPort("CHIPNOTIK"))) PutMsg(el, (struct Message *)m);
    Permit();
    if (el) {
        WaitPort(vuelta);
        GetMsg(vuelta);
        rc = m->rm_Result1;
        if (!rc && m->rm_Result2 && RexxSysBase) { strncpy(texto, (char *)m->rm_Result2, sizeof texto - 1); DeleteArgstring((APTR)m->rm_Result2); }
    }
    FreeVec(m);
    DeleteMsgPort(vuelta);
    return rc;
}

static LONG una(const char *o) {
    LONG rc = manda(o, RXCOMM | RXFF_RESULT);
    printf("%.70s -> %ld %s\n", o, (long)rc, texto);
    if (rc >= 10) { manda("GETERROR", RXCOMM | RXFF_RESULT); printf("    porque: %s\n", texto); }
    return rc;
}

int main(int argc, char **argv) {
    int i, n = 0, diez = 0;
    if (argc < 2) return 20;
    RexxSysBase = (void *)OpenLibrary("rexxsyslib.library", 0);
#ifdef __amigaos4__
    if (RexxSysBase) IRexxSys = (struct RexxSysIFace *)GetInterface(RexxSysBase, "main", 1, NULL);
#endif
    if (!RexxSysBase) printf("(aqui no hay rexxsyslib: solo se ve el RC)\n");
    if (!strcmp(argv[1], "TODAS") && argc == 6) {
        char l[1000], o[1100];
        int k = 0, suenan = 0;
        FILE *f = fopen(argv[2], "r");
        if (!f) return 20;
        while (fgets(l, sizeof l, f)) {
            LONG rc;
            time_t t0;
            if (k++ < atoi(argv[3]) || k > atoi(argv[4])) continue;
            l[strcspn(l, "\n")] = 0;
            snprintf(o, sizeof o, "OPEN \"%s\"", l);
            n++;
            t0 = time(NULL);
            rc = manda(o, RXCOMM);
            if (time(NULL) - t0 > 2) printf("%d s en contestar: %s\n", (int)(time(NULL) - t0), l);
            if (rc < 0) { printf("se ha caido con %s\n", l); break; }
            t0 = time(NULL);
            if (!rc) { suenan++; Delay(50 * atoi(argv[5])); if (manda("GETSTATE", RXCOMM) < 0) { printf("se ha caido tocando %s\n", l); break; } if (time(NULL) - t0 > 2 + atoi(argv[5])) printf("%d s hasta el siguiente: %s\n", (int)(time(NULL) - t0), l); }
        }
        fclose(f);
        printf("%d abiertas, %d suenan\n", n, suenan);
    } else if (!strcmp(argv[1], "AZAR") && argc == 4) {
        char o[80];
        int cuantas = atoi(argv[2]);
        srand((unsigned)atoi(argv[3]));
        for (i = 0; i < cuantas; i++) {
            int k = 1 + rand() % 60, j;
            for (j = 0; j < k; j++) o[j] = (char)(1 + rand() % 255);
            o[k] = 0;
            if (i % 2) memcpy(o, i % 4 == 1 ? "ADD " : "OPEN", 4);
            if (manda(o, RXCOMM) >= 10) diez++; else printf("%s da menos de 10\n", o);
        }
        printf("%d al azar, %d dan 10\n", cuantas, diez);
    } else if (strcmp(argv[1], "MAL")) {
        char o[1200] = "";
        for (i = 1; i < argc; i++) { if (i > 1) strncat(o, " ", sizeof o - strlen(o) - 1); strncat(o, argv[i], sizeof o - strlen(o) - 1); }
        una(o);
    } else {
        static char larga[70000];
        static const char *const malas[] = { "", " ", "NADA", "OPEN", "OPEN \"\"", "OPEN NOHAY:x.mod", "OPEN RAM:", "OPEN SYS:", "OPEN ..", "OPEN /", "OPEN \"RAM:no esta\"", "OPEN \"a", "OPEN a\nb",
            "OPEN RAM:\x07.mod", "OPEN \x9b" "31m", "ADD", "ADD RAM:", "ADD CON:", "ADD NIL:", "OPEN *", "OPENx", "OPEN C:List", "ADD C:List", "OPEN S:Startup-Sequence", "OPEN web:1", "OPEN carpeta:x", "\xff\xfe" };
        static const int largos[] = { 299, 1023, 1024, 1099, 1100, 1101, 1102, 5000, 69000 };
        int cuantas = (int)(sizeof malas / sizeof *malas), de = argc > 3 ? atoi(argv[2]) : 0, hasta = argc > 3 ? atoi(argv[3]) : 99;
        for (i = de; i < hasta && i < cuantas; i++) { n++; if (una(malas[i]) == 10) diez++; }
        for (i = de; i < hasta && i - cuantas < (int)(sizeof largos / sizeof *largos); i++) {
            if (i < cuantas) continue;
            memset(larga, 'a', sizeof larga);
            memcpy(larga, "OPEN ", 5);
            larga[largos[i - cuantas]] = 0;
            n++;
            if (una(larga) == 10) diez++;
        }
        if (hasta >= 99) {
            n++; if (manda("OPEN x", RXFUNC) == 10) diez++;         // no es una orden, es una funcion
            n++; if (manda(NULL, RXCOMM | RXFF_RESULT) == 10) diez++;
        }
        printf("%d malas, %d dan 10\n", n, diez);
    }
#ifdef __amigaos4__
    if (IRexxSys) DropInterface((struct Interface *)IRexxSys);
#endif
    if (RexxSysBase) CloseLibrary((struct Library *)RexxSysBase);
    return 0;
}
