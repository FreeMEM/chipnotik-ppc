// Ocupa el sitio del mando de Chipnotik por D-Bus (teclas multimedia y la barra del escritorio), que aquí no existe: nunca se
// abre, y Chipnotik sigue sin él. El puerto ARexx irá aquí.
#include <stddef.h>
#include <stdint.h>

typedef struct PactoMando PactoMando;

PactoMando *pacto_mando_abre(const uint8_t *corto, const uint8_t *programa) { (void)corto; (void)programa; return NULL; }
void pacto_mando_cierra(PactoMando *m) { (void)m; }
int32_t pacto_mando_orden(PactoMando *m, double *v) { (void)m; (void)v; return 0; }
void pacto_mando_pon(PactoMando *m, int32_t estado, const uint8_t *titulo, const uint8_t *autor, double dura, double va, double volumen) {
    (void)m; (void)estado; (void)titulo; (void)autor; (void)dura; (void)va; (void)volumen;
}
