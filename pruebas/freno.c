// Prueba que se deje en paz al archivo de la música cuando pide calma.
//
// En Linux, las cuentas de bibliotecas/freno.c y cómo se lee de quién es una dirección:
//     gcc -std=gnu17 -g -Wall -Wextra -fsanitize=address,undefined pruebas/freno.c bibliotecas/freno.c -o build/freno && build/freno
// En AmigaOS 4 y MorphOS, el puente entero (bibliotecas/red_puente.c) contra la web de mentira de pruebas/freno_web.py, que hace de
// web de Chipnotik en un puerto y de archivo en el siguiente. El reloj va cien veces más deprisa: cinco minutos son tres segundos.
//     SetEnv CHIPNOTIK_WEB http://10.0.2.2:PUERTO
//     freno PUERTO+1
#include <stdio.h>
#include <stdlib.h>

static int mal;
static void es(const char *que, int bien) { printf("%s%s\n", bien ? "" : "MAL ", que); fflush(stdout); mal += !bien; }

#if defined(__amigaos4__) || defined(__MORPHOS__)
#define PRUEBA_FRENO
#include "../bibliotecas/red_puente.c"
#include <proto/dos.h>

static int entre(long long n, long long a, long long b) { return n >= a && n <= b; }

bool pacto_sistema_escribe(const char *nombre, const char *d, size_t n) { (void)nombre; (void)d; (void)n; return false; }
void pacto_a_latin(const uint8_t *s, char *d, size_t n) { strncpy(d, (const char *)s, n - 1); d[n - 1] = 0; }
uint64_t SDL_GetTicks(void) {
    struct DateStamp d;
    DateStamp(&d);
    return ((uint64_t)d.ds_Minute * 3000u + (uint64_t)d.ds_Tick) * 20u * 100u;
}

static int acaba(PactoRed *r, int i) {
    int e;
    while (!(e = pacto_red_mira(r, i))) Delay(2);
    pacto_red_suelta(r, i);
    return e;
}
static const uint8_t *en(const char *sitio, const char *ruta) {
    static char u[400];
    strcpy(u, sitio); strcat(u, ruta);
    return (const uint8_t *)u;
}
static int pide(PactoRed *r, const char *sitio, const char *ruta) { return acaba(r, pacto_red_pide(r, en(sitio, ruta), 100)); }
static long long falta(PactoRed *r, const char *sitio) { return pacto_red_descansa(r, en(sitio, "/otra")); }

int main(int n, char **a) {
    char otro[64] = "http://10.0.2.2:";
    PactoRed *r = pacto_red_abre();
    int x, y, z;
    if (n != 2 || strlen(a[1]) > 5 || !r) return 20;
    strcat(otro, a[1]);
    es("lo normal llega", pide(r, otro, "/bien") == LLEGO && !falta(r, otro));
    es("lo que no está no frena", pide(r, otro, "/404") == NO_ESTA && !falta(r, otro));
    es("un 500 no frena", pide(r, otro, "/500") == FALLO && !falta(r, otro));
    es("un 422 es que no", pide(r, casa(), "/422?casa") == NIEGA);
    es("la web de Chipnotik no se frena aquí", pide(r, casa(), "/429?casa") == FALLO && !falta(r, casa()) && pide(r, casa(), "/429?casa") == FALLO);
    // Tres seguidas: a la primera dice que pares, y las otras dos ya no salen.
    x = pacto_red_pide(r, en(otro, "/429?una"), 100); y = pacto_red_pide(r, en(otro, "/calla"), 100); z = pacto_red_pide(r, en(otro, "/calla"), 100);
    es("un 429 frena, también a las que esperan turno", acaba(r, x) == ESPERA && acaba(r, y) == ESPERA && acaba(r, z) == ESPERA && entre(falta(r, otro), 1, 450));
    es("mientras descansa no se le llama", pide(r, otro, "/calla") == ESPERA);
    es("a la web de Chipnotik, sí", pide(r, casa(), "/bien") == LLEGO);
    while (falta(r, otro)) Delay(5);
    es("después se le vuelve a pedir, y la pausa es el doble", pide(r, otro, "/429?dos") == ESPERA && entre(falta(r, otro), 400, 750));
    while (falta(r, otro)) Delay(5);
    es("si contesta bien, se empieza de nuevo", pide(r, otro, "/bien") == LLEGO && pide(r, otro, "/429?tres") == ESPERA && entre(falta(r, otro), 100, 450));
    while (falta(r, otro)) Delay(5);
    es("espera lo que le digan", pide(r, otro, "/503?ra=3000") == ESPERA && entre(falta(r, otro), 2800, 3150));
    pacto_red_cierra(r);
    puts(mal ? "hay fallos" : "todo correcto");
    return mal ? 10 : 0;
}

#else
#include "../bibliotecas/descarga.c"
#include "../bibliotecas/freno.h"

int main(void) {
    Frenos f = { 0 };
    const char *s = "modland.com:443";
    char a[LARGO_SITIO], b[200];
    uint32_t t = 1000, pausa[] = { 300, 600, 1200, 2400, 4800, 7200, 7200 };
    int i;
    size_t k;
    es("sin nada, no descansa nadie", !freno_falta(&f, s, t) && !freno_falta(&f, "", t));
    for (i = 0; i < 7; i++) {
        freno_pon(&f, s, 0, t, 151 * 7);
        es("cada vez seguida, el doble, hasta dos horas", freno_falta(&f, s, t) == pausa[i] && freno_falta(&f, s, t + pausa[i] - 1) == 1);
        t += pausa[i];
        es("y se acaba", !freno_falta(&f, s, t));
    }
    freno_quita(&f, s, t); freno_pon(&f, s, 0, t, 150);
    es("si ha contestado bien, otra vez la corta, con algo al azar", freno_falta(&f, s, t) == 450);
    freno_pon(&f, s, 0, t + 1, 0);
    es("dos a la vez cuentan como una", freno_falta(&f, s, t) == 450 && f.f[0].veces == 1);
    freno_quita(&f, s, t + 2);
    es("lo que llega mientras descansa no lo acorta", freno_falta(&f, s, t) == 450 && f.f[0].veces == 1);
    freno_pon(&f, s, 4000000000u, t, 0);
    es("nunca más de un día", freno_falta(&f, s, t) == 86400);
    freno_pon(&f, s, 10, t + 5, 0);
    es("ni se acorta porque otra diga menos", freno_falta(&f, s, t) == 86400);
    for (i = 0; i < 9; i++) { snprintf(b, sizeof b, "sitio%d:443", i); freno_pon(&f, b, 1000 + i, t, 0); }
    es("con más sitios de los que caben, se quedan los que más tienen que esperar y el último", freno_falta(&f, "sitio8:443", t) == 1008 && freno_falta(&f, s, t) == 86400 && !freno_falta(&f, "sitio0:443", t));
    memset(b, 'a', sizeof b - 1); b[sizeof b - 1] = 0; freno_pon(&f, b, 0, t, 0); freno_pon(&f, "", 0, t, 0);
    es("un nombre enorme o vacío no entra", !freno_falta(&f, b, t) && !freno_falta(&f, "", t));
    es("de quién es", descarga_sitio("https://ModLand.com/pub/x%20y", false, a, sizeof a) && !strcmp(a, s));
    es("con su puerta", descarga_sitio("https://a.b:8080", false, a, sizeof a) && !strcmp(a, "a.b:8080"));
    es("de nadie", !descarga_sitio("http://modland.com/", false, a, sizeof a) && !*a && !descarga_sitio("no es nada", true, a, sizeof a) && !*a);
    memset(b, 'a', sizeof b); memcpy(b, "https://", 8); b[8 + 127] = 0;
    for (k = 0; k < sizeof a; k++) { char *c = malloc(k + 1); if (k) descarga_sitio(b, false, c, k); free(c); }
    es("el más largo cabe", descarga_sitio(b, false, a, sizeof a) && strlen(a) == 131);
    puts(mal ? "hay fallos" : "todo correcto");
    return mal != 0;
}
#endif
