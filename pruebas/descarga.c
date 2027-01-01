// bibliotecas/descarga.c a solas: baja una dirección y escribe lo que ha llegado. En Linux, para pruebas/descarga.py; en AmigaOS 4 y
// MorphOS, para ver cómo se porta con su red y su cifrado.
//     descarga URL TOPE [http]      sale con 1 si llegó, 2 si no está, 3 si falla, 4 si la llave no vale, 5 si dice que no y 6 si
//                                   pide calma, y en ese caso con los segundos entre paréntesis. Dice por qué en la salida
//                                   de errores. Con las variables LLAVE, CUERPO y QUIEN, pide con esa llave, manda eso y se llama así
//     descarga pagina CAMINO        sale con 0 si esa página de la web se puede abrir en el navegador, y con 1 si no
//     descarga VECES URL URL ...    (solo en un Amiga) las baja todas esas veces, y de cada una dice cómo ha ido, cuánto ocupa y cuánto tarda
#include "../bibliotecas/descarga.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifndef PRUEBA
#define __USE_INLINE__
#include <proto/dos.h>
#include <proto/exec.h>

static int varias(Enlace *e, int argc, char **argv) {
    int i, k, bien = 0, van = 0;
    for (i = 0; i < atoi(argv[1]); i++) for (k = 2; k < argc; k++) {
        Descarga d = { 0 };
        time_t t0 = time(NULL);
        int r;
        d.tope = 8000000;
        d.sin_cifrar = true;
        r = descarga(e, argv[k], &d);
        van++; bien += r == 1;
        printf("%d, %lu bytes, %d s. %s\n", r, (unsigned long)d.n, (int)(time(NULL) - t0), d.motivo);
        fflush(stdout);
        descarga_suelta(&d);
        Delay(25);
    }
    printf("%d de %d\n", bien, van);
    return 0;
}
#endif

int main(int argc, char **argv) {
    Enlace e = { 0 };
    Descarga d = { 0 };
    int r;
    if (argc < 3) return 9;
    if (!strcmp(argv[1], "pagina")) return !pagina_vale(argv[2]);
#ifndef PRUEBA
    FindTask(NULL)->tc_UserData = &e;                    // (en MorphOS, descarga.c lo busca ahí)
    if (atoi(argv[1])) { r = varias(&e, argc, argv); enlace_cierra(&e); return r; }
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    d.tope = (size_t)atol(argv[2]);
    d.sin_cifrar = argc > 3;
    d.llave = getenv("LLAVE");
    d.cuerpo = getenv("CUERPO");
    d.quien = getenv("QUIEN");
    r = descarga(&e, argv[1], &d);
    fwrite(d.d, 1, d.n, stdout);
    fputs(d.motivo, stderr);
    if (r == 6) fprintf(stderr, " (%lu)", (unsigned long)d.espera);
    descarga_suelta(&d);
    enlace_cierra(&e);
    return r;
}
