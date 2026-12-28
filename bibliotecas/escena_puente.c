// Ocupa el sitio de la ventana de vídeo de Chipnotik, que en Linux es un navegador: aquí no hay ninguna.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct PactoEscena PactoEscena;

PactoEscena *pacto_escena_abre(void) { return NULL; }
void pacto_escena_cierra(PactoEscena *e) { (void)e; }
void pacto_escena_quita(PactoEscena *e) { (void)e; }
bool pacto_escena_manda(PactoEscena *e, const uint8_t *orden) { (void)e; (void)orden; return false; }
int32_t pacto_escena_ve(PactoEscena *e, const uint8_t *orden, const uint8_t *fuera) { (void)e; (void)orden; (void)fuera; return 0; }
int32_t pacto_escena_mira(PactoEscena *e, double *d) { (void)e; (void)d; return 0; }
