/* suma fichero: su suma (FNV-1a de 64 bits) y sus bytes, para comparar un WAV sin sacarlo de la máquina (pruebas/maquina.py). */
#include <stdio.h>
int main(int n, char **v) {
    static unsigned char b[65536];
    unsigned long long h = 0xCBF29CE484222325ULL;
    unsigned long total = 0;
    size_t c, i;
    FILE *f = n > 1 ? fopen(v[1], "rb") : 0;
    if (!f) return 10;
    while ((c = fread(b, 1, sizeof b, f)) > 0) {
        for (i = 0; i < c; i++) h = (h ^ b[i]) * 0x100000001B3ULL;
        total += c;
    }
    fclose(f);
    printf("%08lx%08lx %lu\n", (unsigned long)(h >> 32), (unsigned long)(h & 0xFFFFFFFFu), total);
    return 0;
}
