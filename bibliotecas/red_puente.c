// Ocupa el sitio de la red de Chipnotik (curl): todavía no se conecta a ninguna parte. Es el paso 6 de docs/PLAN.md.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct PactoRed PactoRed;

const uint8_t *pacto_red_casa(void) { return (const uint8_t *)""; }
PactoRed *pacto_red_abre(void) { return NULL; }
void pacto_red_cierra(PactoRed *r) { (void)r; }
int32_t pacto_red_pide(PactoRed *r, const uint8_t *url, int64_t tope) { (void)r; (void)url; (void)tope; return -1; }
int32_t pacto_red_mira(PactoRed *r, int32_t i) { (void)r; (void)i; return 3; }
int64_t pacto_red_largo(PactoRed *r, int32_t i) { (void)r; (void)i; return 0; }
int32_t pacto_red_copia(PactoRed *r, int32_t i, int64_t de, uint8_t *a) { (void)r; (void)i; (void)de; (void)a; return 0; }
void pacto_red_suelta(PactoRed *r, int32_t i) { (void)r; (void)i; }
bool pacto_red_carpeta(const uint8_t *ruta) { (void)ruta; return false; }
