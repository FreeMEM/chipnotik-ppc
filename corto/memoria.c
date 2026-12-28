/* La memoria del programa, en vez de la de wasm2c (wasm-rt-mem-impl.c). Aquella pide un bloque nuevo y lo copia todo cada
   vez que crece, y Pacto la hace crecer de 64 en 64 KB: en AmigaOS 4, donde newlib no aprovecha enseguida los bloques
   grandes que se sueltan, se acababa la memoria del sistema con 16 MB en uso. Aquí se pide de más, y crecer casi siempre es
   mover un puntero.

   Solo hay una memoria, la de un programa. En big-endian está del revés (el byte 0 al final), así que crece hacia abajo.
   Los límites los comprueba el código que hace wasm2c en cada acceso, con `size`: lo que se pide de más no es accesible. */
#include <stdlib.h>
#include <string.h>
#include "wasm-rt.h"

enum { PAGINA = 65536 };
/* De más al empezar, y tope de memoria: ninguna canción debería acercarse, y una estropeada no debe llevarse el sistema. */
#define DE_MAS (16u << 20)
#define TOPE (512u << 20)

static uint8_t *bloque;
static uint32_t cabe;

static void coloca(wasm_rt_memory_t *m, uint32_t bytes) {
#if WABT_BIG_ENDIAN
    m->data_end = bloque + cabe;
    m->data = m->data_end - bytes;
#else
    m->data = bloque;
    m->data_end = bloque + bytes;
#endif
    m->size = bytes;
    m->pages = bytes / PAGINA;
}

void wasm_rt_allocate_memory(wasm_rt_memory_t *m, uint64_t paginas, uint64_t tope, bool es64, uint32_t pagina) {
    if (bloque || es64 || pagina != PAGINA || paginas > TOPE / PAGINA) abort();
    cabe = (uint32_t)paginas * PAGINA + DE_MAS;
    if (!(bloque = malloc(cabe))) { cabe = (uint32_t)paginas * PAGINA; if (!(bloque = malloc(cabe))) wasm_rt_trap(WASM_RT_TRAP_OOB); }
    m->max_pages = tope;
    m->is64 = es64;
    m->page_size = pagina;
    coloca(m, (uint32_t)paginas * PAGINA);
    memset(m->data, 0, (uint32_t)paginas * PAGINA);
}

/* Las páginas que había, o -1 si no hay sitio. */
uint64_t wasm_rt_grow_memory(wasm_rt_memory_t *m, uint64_t mas) {
    uint64_t habia = m->pages;
    uint32_t antes = (uint32_t)m->size, bytes;
    if (!mas) return habia;
    if (mas > TOPE / PAGINA || habia + mas > m->max_pages || habia + mas > TOPE / PAGINA) return (uint64_t)-1;
    bytes = (uint32_t)(habia + mas) * PAGINA;
    if (bytes > cabe) {
        uint32_t nuevo = bytes + bytes / 2 < TOPE ? bytes + bytes / 2 : TOPE;
        uint8_t *b = malloc(nuevo), *viejo = bloque;
        if (!b) { nuevo = bytes; if (!(b = malloc(nuevo))) return (uint64_t)-1; }
#if WABT_BIG_ENDIAN
        memcpy(b + nuevo - antes, m->data, antes);
#else
        memcpy(b, m->data, antes);
#endif
        bloque = b;
        cabe = nuevo;
        free(viejo);
    }
    coloca(m, bytes);
#if WABT_BIG_ENDIAN
    memset(m->data, 0, bytes - antes);
#else
    memset(m->data + antes, 0, bytes - antes);
#endif
    return habia;
}

void wasm_rt_free_memory(wasm_rt_memory_t *m) { free(bloque); bloque = 0; cabe = 0; m->data = m->data_end = 0; m->size = m->pages = 0; }
