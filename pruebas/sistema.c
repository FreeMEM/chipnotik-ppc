// Prueba lo de bibliotecas/sistema_puente.c que no depende del sistema: las preferencias guardadas y las de AHI, también estropeadas.
//     gcc -std=gnu17 -g -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined pruebas/sistema.c -o build/sistema && build/sistema
#include "../bibliotecas/sistema_puente.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static uint8_t *pon4(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; return p + 4; }

// Un fichero de preferencias de AHI con las unidades 0 a `n`-1, cada una con su modo.
static size_t ahi(uint8_t *b, int n) {
    uint8_t *p = b;
    int i;
    memcpy(p, "FORM", 4); p = pon4(p + 4, 0); memcpy(p, "PREF", 4); p += 4;
    memcpy(p, "PRHD", 4); p = pon4(p + 4, 5); memset(p, 0, 6); p += 6;       // impar, con su relleno
    memcpy(p, "AHIG", 4); p = pon4(p + 4, 16); memset(p, 0xFF, 16); p += 16;
    for (i = 0; i < n; i++) {
        memcpy(p, "AHIU", 4); p = pon4(p + 4, 36); memset(p, 0, 36);
        p[0] = (uint8_t)i; pon4(p + 4, 0x20001u + (uint32_t)i); p += 36;
    }
    pon4(b + 4, (uint32_t)(p - b - 8));
    return (size_t)(p - b);
}

static const char *vale(const char *clave) {
    int i;
    for (i = 0; i < cuantas; i++) if (!strcmp(guardadas[i].clave, clave)) return guardadas[i].valor;
    return "";
}

// En memoria justa, para que AddressSanitizer vea un byte de más.
static void reparte_copia(const char *t, size_t n) { char *b = malloc(n + 1); memcpy(b, t, n); b[n] = 0; reparte(b); free(b); }

int main(void) {
    uint8_t b[400], *c;
    bool hay[UNIDADES];
    uint32_t modo[UNIDADES] = { 0 };
    size_t n = ahi(b, 6), i;
    char t[TOPE], u[TOPE];
    int v, k;
    // Las unidades. La 4 y la 5 no existen en las preferencias: no se cuentan ni se escriben fuera.
    lee_unidades(b, n, hay, modo);
    for (v = 0; v < UNIDADES; v++) assert(hay[v] && modo[v] == 0x20001u + (uint32_t)v);
    n = ahi(b, 2);
    lee_unidades(b, n, hay, modo);
    assert(hay[0] && hay[1] && !hay[2] && !hay[3]);
    // Cortado por cualquier sitio, y con cualquier byte cambiado al azar.
    for (i = 0; i <= n; i++) { c = malloc(i ? i : 1); memcpy(c, b, i); lee_unidades(c, i, hay, modo); free(c); }
    srand(1);
    for (k = 0; k < 300000; k++) {
        c = malloc(n); memcpy(c, b, n);
        for (v = 1 + rand() % 4; v; v--) c[(size_t)rand() % n] = rand() % 3 ? (uint8_t)rand() : 0xFF;
        lee_unidades(c, n, hay, modo);
        free(c);
    }
    // Lo guardado: se queda lo último de cada clave, y lo que no vale se salta.
    reparte_copia("salida=2\noidas=no\nsalida=3\nMAL=1\n=x\nsin igual\nraya\t=1\nvacia=\n", 60);
    assert(cuantas == 3 && !strcmp(vale("salida"), "3") && !strcmp(vale("oidas"), "no") && !*vale("vacia"));
    assert(!apunta("salida", "1\n2") && !apunta("", "1") && !strcmp(vale("salida"), "3"));
    n = junta(t);
    assert(n == strlen("salida=3\noidas=no\nvacia=\n") && !memcmp(t, "salida=3\noidas=no\nvacia=\n", n));
    // Lleno hasta arriba cabe, y una más no entra.
    cuantas = 0;
    memset(u, 'v', LARGO - 1); u[LARGO - 1] = 0;
    for (v = 0; v < CUANTAS; v++) { char q[32]; memset(q, 'a', 31); q[31] = 0; q[0] = (char)('a' + v % 26); q[1] = (char)('a' + v / 26); assert(apunta(q, u)); }
    assert(!apunta("otra", "1"));
    n = junta(t);
    assert(n <= TOPE);
    reparte_copia(t, n);
    assert(cuantas == CUANTAS && junta(u) == n && !memcmp(t, u, n));
    for (k = 0; k < 100000; k++) {
        size_t m = (size_t)rand() % 80;
        for (i = 0; i < m; i++) t[i] = "ab=\n\t\0z\xff"[rand() % 8];
        reparte_copia(t, m);
        assert(junta(u) <= TOPE);
    }
    assert(es_unidad("0") == 0 && es_unidad("3") == 3 && es_unidad("4") < 0 && es_unidad("") < 0 && es_unidad("12") < 0 && es_unidad("-1") < 0);
    // Lo que se enseña: seis datos por línea, en UTF-8, pase lo que pase con el nombre.
    lleva = 0; texto[0] = 0;
    pon_unidad(0, true, true, "Paula: \xe9st\xe9reo\t++\n");
    pon_unidad(1, false, false, "");
    pon_unidad(2, false, true, "");
    assert(!strcmp(texto, "una-de\tsalida\tSalida de sonido (AHI)\t0\tsi\tUnidad 0: Paula: éstéreo++\n"
                          "una-de\tsalida\tSalida de sonido (AHI)\t1\tno\tUnidad 1 (sin configurar)\n"
                          "una-de\tsalida\tSalida de sonido (AHI)\t2\tno\tUnidad 2\n"));
    puts("sistema: bien");
    return 0;
}
