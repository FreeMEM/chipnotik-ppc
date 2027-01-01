// Encoge y estira la ventana de Chipnotik desde otro programa, como quien arrastra la esquina, y dice cuánto mide cada vez.
//
//     ventana TODOS          pasa por muchos tamaños, sin bajar del mínimo que pone la ventana
//     ventana TODOS FUERZA   lo mismo, quitándole antes el mínimo: así se llega a ventanas menores que el dibujo
//                            (no menos de 110 por fuera: AmigaOS 4 se queda parado entero si la ventana es más estrecha que sus botones)
//     ventana AN AL          la deja por dentro de ese tamaño, o de lo que la ventana permita
//     ventana ZOOM           pulsa el botón de zoom
//
// Acaba con 10 si la ventana desaparece a mitad, que es que el programa se ha cerrado.
#define __USE_INLINE__
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __amigaos4__
struct Library *IntuitionBase;
struct IntuitionIFace *IIntuition;
#endif

enum { ENCOGE = 1, FUERZA = 2, ZOOM = 3, MIRA = 4 };

// La ventana de la primera vez: el aviso de que se ha cerrado (lanzador.c) se llama igual, y no es ella.
static struct Window *la;

// Busca la ventana y le hace algo. En t deja lo que mide por dentro y su mínimo por fuera.
static BOOL hace(int que, int an, int al, int *t) {
    struct Screen *s;
    struct Window *w = NULL;
    ULONG c = LockIBase(0);
    for (s = ((struct IntuitionBase *)IntuitionBase)->FirstScreen; s && !w; s = s->NextScreen)
        for (w = s->FirstWindow; w; w = w->NextWindow) if (la ? w == la : w->Title && !strcmp((const char *)w->Title, "Chipnotik")) break;
    if (w) {
        t[0] = w->Width - w->BorderLeft - w->BorderRight;
        t[1] = w->Height - w->BorderTop - w->BorderBottom;
        t[2] = w->MinWidth;
        t[3] = w->MinHeight;
        an += w->BorderLeft + w->BorderRight;
        al += w->BorderTop + w->BorderBottom;
    }
    UnlockIBase(c);
    if (!w) return FALSE;
    la = w;
    if (que == FUERZA) WindowLimits(w, 110, 110, 0, 0);
    if (que == ZOOM) ZipWindow(w);
    if (que == ENCOGE || que == FUERZA) ChangeWindowBox(w, w->LeftEdge, w->TopEdge, an, al);
    return TRUE;
}

static int prueba(int que, int an, int al, int espera) {
    int t[4];
    if (!hace(que, an, al, t)) { printf("no hay ventana\n"); return 10; }
    Delay(espera);
    if (!hace(MIRA, 0, 0, t)) { printf("pedido %d x %d: LA VENTANA HA DESAPARECIDO\n", an, al); return 10; }
    printf("pedido %d x %d: mide %d x %d (por fuera, no menos de %d x %d)\n", an, al, t[0], t[1], t[2], t[3]);
    fflush(stdout);
    return 0;
}

int main(int n, char **a) {
    static const int an[] = { 1120, 900, 821, 819, 700, 641, 640, 600, 589, 587, 500, 400, 321, 320, 200, 100, 40, 1, 1000 };
    static const int al[] = { 720, 600, 480, 421, 420, 419, 300, 200, 100, 40, 1, 700 };
    int i, r = 0, que = n > 2 && !strcmp(a[2], "FUERZA") ? FUERZA : ENCOGE;
#ifdef __amigaos4__
    // (el sistema las recoge al acabar)
    IntuitionBase = OpenLibrary("intuition.library", 50);
    if (!IntuitionBase || !(IIntuition = (struct IntuitionIFace *)GetInterface(IntuitionBase, "main", 1, NULL))) return 20;
#endif
    if (n > 1 && !strcmp(a[1], "ZOOM")) return prueba(ZOOM, 0, 0, 50);
    if (n > 2 && que == ENCOGE) return prueba(ENCOGE, atoi(a[1]), atoi(a[2]), 50);
    for (i = 0; i < (int)(sizeof an / sizeof *an) && !r; i++) r = prueba(que, an[i], 700, 40);
    for (i = 0; i < (int)(sizeof al / sizeof *al) && !r; i++) r = prueba(que, 1000, al[i], 40);
    for (i = 0; i < (int)(sizeof al / sizeof *al) && !r; i++) r = prueba(que, an[i + 6], al[i], 40);
    printf(r ? "MAL\n" : "aguanta todos\n");
    return r;
}
