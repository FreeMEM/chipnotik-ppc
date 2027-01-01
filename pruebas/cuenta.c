// Cuenta las instrucciones que ejecuta un programa de PowerPC, cuántas son de decimales, y en qué funciones. Es un añadido de qemu-ppc, y lo
// maneja pruebas/gasta.sh. No depende de lo cargado que esté el ordenador, que es lo que estropea las medidas hechas con el reloj.
#include <qemu-plugin.h>
#include <glib.h>
#include <stdio.h>
#include <string.h>
QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;
enum { TOPE = 6000 };
typedef struct { uint64_t todas, deci, divi, n[TOPE]; } C;
static struct qemu_plugin_scoreboard *s;
static GHashTable *de; static const char *nombre[TOPE]; static int van = 1;
static GMutex m;
static void tb(struct qemu_plugin_tb *t, void *nada) {
    size_t i, n = qemu_plugin_tb_n_insns(t); uint64_t f = 0, d = 0;
    for (i = 0; i < n; i++) { uint8_t b[4]; struct qemu_plugin_insn *x = qemu_plugin_tb_get_insn(t, i); if (qemu_plugin_insn_data(x, b, 4) != 4) continue;
        uint32_t w = b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; int o = w >> 26, e = w >> 1 & 31, x10 = w >> 1 & 1023;
        if (o == 59 || o == 63) { f++; if (e == 18 || e == 22) d++; }
        if (o == 31 && ((x10 & 511) == 459 || (x10 & 511) == 491)) d++; }
    const char *y = qemu_plugin_insn_symbol(qemu_plugin_tb_get_insn(t, 0)); int k = 0;
    g_mutex_lock(&m);
    if (y) { k = GPOINTER_TO_INT(g_hash_table_lookup(de, y)); if (!k && van < TOPE) { k = van++; nombre[k] = g_strdup(y); g_hash_table_insert(de, (gpointer)nombre[k], GINT_TO_POINTER(k)); } }
    g_mutex_unlock(&m);
#define U(c) ((qemu_plugin_u64){ s, offsetof(C, c) })
    qemu_plugin_register_vcpu_tb_exec_inline_per_vcpu(t, QEMU_PLUGIN_INLINE_ADD_U64, U(todas), n);
    if (f) qemu_plugin_register_vcpu_tb_exec_inline_per_vcpu(t, QEMU_PLUGIN_INLINE_ADD_U64, U(deci), f);
    if (d) qemu_plugin_register_vcpu_tb_exec_inline_per_vcpu(t, QEMU_PLUGIN_INLINE_ADD_U64, U(divi), d);
    qemu_plugin_register_vcpu_tb_exec_inline_per_vcpu(t, QEMU_PLUGIN_INLINE_ADD_U64, ((qemu_plugin_u64){ s, offsetof(C, n) + k * 8 }), n);
}
static void fin(void *p) {
    FILE *o = fopen(g_getenv("CUENTA") ? g_getenv("CUENTA") : "/dev/stderr", "w"); int i;
    fprintf(o, "TOTAL %lu %lu %lu\n", qemu_plugin_u64_sum(U(todas)), qemu_plugin_u64_sum(U(deci)), qemu_plugin_u64_sum(U(divi)));
    for (i = 0; i < van; i++) { uint64_t v = qemu_plugin_u64_sum((qemu_plugin_u64){ s, offsetof(C, n) + i * 8 }); if (v) fprintf(o, "%lu %s\n", v, i ? nombre[i] : "?"); }
    fclose(o);
}
QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id, const qemu_info_t *info, int argc, char **argv) {
    de = g_hash_table_new(g_str_hash, g_str_equal); s = qemu_plugin_scoreboard_new(sizeof(C));
    qemu_plugin_register_vcpu_tb_trans_cb(id, tb, NULL); qemu_plugin_register_atexit_cb(id, fin, NULL); return 0;
}
