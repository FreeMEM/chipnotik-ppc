// Bajar un fichero por https, para bibliotecas/red_puente.c. Está aparte para poder probarlo en Linux con servidores que se portan
// mal: pruebas/descarga.py.
#ifndef DESCARGA_H
#define DESCARGA_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Lo que un proceso tiene abierto para conectarse: la red y el cifrado del sistema. Cada proceso, lo suyo.
typedef struct Enlace {
    void *red, *red_i;                                   // bsdsocket.library y, en AmigaOS 4, su interfaz
    void *cifra, *cifra_i, *maestra, *maestra_i;         // AmiSSL, o la OpenSSL de MorphOS
    void *reglas;                                        // SSL_CTX
} Enlace;

// Una descarga. Lo que llega crece en `d`, que se suelta con descarga_suelta.
typedef struct Descarga {
    size_t tope;                                         // si ocupa más, falla
    uint8_t *d;
    size_t n, cabe;
    volatile bool deja;                                  // ya no se quiere: se corta en cuanto se pueda
    bool sin_cifrar;                                     // vale http, que solo es para probar
    char motivo[160];                                    // si falla, por qué
} Descarga;

// 1 si ha llegado, 2 si allí no está, 3 si no se ha podido.
int descarga(Enlace *e, const char *url, Descarga *d);
void descarga_suelta(Descarga *d);
void enlace_cierra(Enlace *e);

// ¿Es una dirección que se puede pedir? https (o http si `sin_cifrar`), una máquina y un camino sin nada raro.
bool descarga_vale(const char *url, bool sin_cifrar);
#endif
