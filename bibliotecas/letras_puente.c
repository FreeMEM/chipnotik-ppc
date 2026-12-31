// Letras con FreeType para bibliotecas/letras.pacto. Ni AmigaOS 4 ni MorphOS tienen Fontconfig, que en Linux busca los tipos
// instalados: aquí van con el programa, en su cajón "letras", y solo se conocen los que Chipnotik pide.
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct PactoTipo {
    FT_Library lib;
    FT_Face cara, otras[2];                              // el tipo, y los de los caracteres que a este le faltan
    int px, buscadas;
} PactoTipo;

void pacto_letras_cierra(PactoTipo *t) {
    if (!t) return;
    for (int i = 0; i < 2; i++) if (t->otras[i]) FT_Done_Face(t->otras[i]);
    if (t->cara) FT_Done_Face(t->cara);
    if (t->lib) FT_Done_FreeType(t->lib);
    free(t);
}

static FT_Face abre(PactoTipo *t, const char *fichero) {
    char ruta[128] = "PROGDIR:letras/";
    FT_Face c = NULL;
    strncat(ruta, fichero, sizeof ruta - strlen(ruta) - 1);
    if (FT_New_Face(t->lib, ruta, 0, &c)) return NULL;
    if (FT_Set_Pixel_Sizes(c, 0, (FT_UInt)t->px)) { FT_Done_Face(c); return NULL; }
    return c;
}

PactoTipo *pacto_letras_abre(const uint8_t *nombre, int32_t px) {
    const char *n = (const char *)nombre;
    PactoTipo *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->px = px;
    if (!FT_Init_FreeType(&t->lib))
        t->cara = abre(t, strstr(n, "Mono") ? "NotoSansMono-Regular.ttf" : strstr(n, ":bold") ? "NotoSans-Bold.ttf" : "NotoSans-Regular.ttf");
    if (!t->cara) { pacto_letras_cierra(t); return NULL; }
    return t;
}

// d: lo que sube y lo que baja una línea, en píxeles.
void pacto_letras_altura(PactoTipo *t, int32_t *d) {
    d[0] = (int32_t)(t->cara->size->metrics.ascender >> 6);
    d[1] = (int32_t)(-t->cara->size->metrics.descender >> 6);
}

// Dibuja un carácter en m (hasta 64 por 64, por filas). d: ancho, alto, izquierda, arriba y avance en 1/64 de píxel.
int32_t pacto_letras_dibuja(PactoTipo *t, uint32_t c, uint8_t *m, int32_t *d) {
    FT_UInt g = FT_Get_Char_Index(t->cara, c);
    FT_Face cara = t->cara;
    FT_GlyphSlot s;
    FT_Bitmap *b;
    int an, al, y;
    memset(d, 0, 5 * sizeof *d);
    if (!g && c > 127) {
        // Las flechas y dibujos de este tamaño están en el Mono. El japonés, en otras.ttf, si se pone: ocupa mucho y no todos lo querrán.
        static const char *const ficheros[2] = { "NotoSansMono-Regular.ttf", "otras.ttf" };
        for (int i = 0; i < 2 && !g; i++) {
            if (!(t->buscadas & 1 << i)) { t->buscadas |= 1 << i; t->otras[i] = abre(t, ficheros[i]); }
            if (t->otras[i] && (g = FT_Get_Char_Index(t->otras[i], c))) cara = t->otras[i];
        }
    }
    if (FT_Load_Glyph(cara, g, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT)) return 0;
    s = cara->glyph;
    b = &s->bitmap;
    an = b->width > 64 ? 64 : (int)b->width;
    al = b->rows > 64 ? 64 : (int)b->rows;
    if (b->pixel_mode != FT_PIXEL_MODE_GRAY) an = al = 0;
    for (y = 0; y < al; y++) memcpy(m + y * an, b->buffer + y * b->pitch, (size_t)an);
    d[0] = an; d[1] = al; d[2] = s->bitmap_left; d[3] = s->bitmap_top; d[4] = (int32_t)s->advance.x;
    return g != 0;
}
