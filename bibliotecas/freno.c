// Dejar en paz a quien lo pide. Si el archivo de la música contesta que se le pide demasiado (429 o 503), hasta que pase un rato no se
// le llama. Hace lo mismo que bibliotecas/red_puente.c de Chipnotik: la pausa es la que diga él, y como poco cinco minutos, el doble
// cada vez seguida hasta dos horas. Se le suma algo al azar para que no vuelvan todos los Chipnotik a la vez. Se olvida al cerrar.
#include "freno.h"
#include <string.h>

enum { PAUSA_MENOR = 300, PAUSA_MAYOR = 7200, UN_DIA = 86400 };

static Freno *el_de(Frenos *f, const char *sitio) {
    int i;
    for (i = 0; *sitio && i < SITIOS; i++) if (!strcmp(f->f[i].sitio, sitio)) return &f->f[i];
    return NULL;
}

uint32_t freno_falta(const Frenos *f, const char *sitio, uint32_t ahora) {
    const Freno *d = el_de((Frenos *)f, sitio);
    return d && d->hasta > ahora ? d->hasta - ahora : 0;
}

void freno_pon(Frenos *f, const char *sitio, uint32_t pide, uint32_t ahora, uint32_t azar) {
    Freno *d = el_de(f, sitio);
    uint32_t pausa = 0, i;
    if (!*sitio || strlen(sitio) >= LARGO_SITIO) return;
    if (!d) {
        // Si no caben más, se olvida el que antes acaba.
        for (d = f->f, i = 1; i < SITIOS; i++) if (f->f[i].hasta < d->hasta) d = &f->f[i];
        memset(d, 0, sizeof *d);
        strcpy(d->sitio, sitio);
    }
    // Si ya descansa es que esta iba de camino: no cuenta como otra vez.
    if (d->hasta <= ahora) {
        pausa = PAUSA_MENOR;
        for (i = 0; i < d->veces && pausa < PAUSA_MAYOR; i++) pausa *= 2;
        if (pausa > PAUSA_MAYOR) pausa = PAUSA_MAYOR;
        d->veces++;
    }
    if (pide > UN_DIA) pide = UN_DIA;
    if (pide > pausa) pausa = pide;
    if (!pausa) return;
    pausa += azar % (PAUSA_MENOR / 2 + 1);
    if (ahora + pausa > d->hasta) d->hasta = ahora + pausa;
}

void freno_quita(Frenos *f, const char *sitio, uint32_t ahora) {
    Freno *d = el_de(f, sitio);
    if (d && d->hasta <= ahora) d->veces = 0;
}
