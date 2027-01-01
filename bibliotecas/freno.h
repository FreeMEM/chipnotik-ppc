// Los sitios que han contestado que se les pide demasiado, y cuánto les falta para poder pedirles algo otra vez. Para
// bibliotecas/red_puente.c. Está aparte para poder probarlo en Linux: pruebas/freno.c.
#ifndef FRENO_H
#define FRENO_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SITIOS 4
#define LARGO_SITIO 140
typedef struct Freno {
    char sitio[LARGO_SITIO];                             // "modland.com:443", o vacío
    uint32_t hasta;                                      // en segundos de un reloj que no salta
    uint32_t veces;                                      // las que lleva seguidas
} Freno;
typedef struct Frenos { Freno f[SITIOS]; } Frenos;

// Cuántos segundos le quedan de descanso a un sitio; 0, ninguno.
uint32_t freno_falta(const Frenos *f, const char *sitio, uint32_t ahora);
// Ha pedido calma. `pide` son los segundos que dice él, o 0, y `azar`, cualquier número.
void freno_pon(Frenos *f, const char *sitio, uint32_t pide, uint32_t ahora, uint32_t azar);
// Ha contestado bien: la próxima pausa vuelve a ser la más corta.
void freno_quita(Frenos *f, const char *sitio, uint32_t ahora);
#endif
