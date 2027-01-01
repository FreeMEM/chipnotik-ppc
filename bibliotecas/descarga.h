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
    // Lo que va a la cuenta de alguien: la llave, en su cabecera, y lo que se manda. Con cualquiera de las dos no se sigue a otra
    // dirección. NULL si no hay; son de quien llama.
    const char *llave, *cuerpo;
    const char *quien;                                   // con qué nombre se presenta; NULL, "Chipnotik"
    uint32_t espera;                                     // si pide que se vuelva luego, dentro de cuántos segundos. 0, no lo ha dicho
    char motivo[160];                                    // si falla, por qué
} Descarga;

// 1 si ha llegado, 2 si allí no está, 3 si no se ha podido, 4 si la llave ya no vale, 5 si dice que no y 6 si se le pide demasiado.
int descarga(Enlace *e, const char *url, Descarga *d);
void descarga_suelta(Descarga *d);
void enlace_cierra(Enlace *e);

// ¿Es una dirección que se puede pedir? https (o http si `sin_cifrar`), una máquina y un camino sin nada raro.
bool descarga_vale(const char *url, bool sin_cifrar);
// De quién es: la máquina, en minúsculas, y la puerta, "modland.com:443".
bool descarga_sitio(const char *url, bool sin_cifrar, char *a, size_t cabe);

// ¿Es una llave como las que da la web? Letras y números, de 20 a LARGO_LLAVE: va en una cabecera, y nada más puede ir.
#define LARGO_LLAVE 80
bool llave_vale(const char *t);
// ¿Es una página de la web de Chipnotik que se puede abrir en el navegador? `camino` es lo que va detrás de la máquina.
bool pagina_vale(const char *camino);
// Borra algo de la memoria, aunque ya no se vaya a leer.
void borra(void *p, size_t n);
#endif
