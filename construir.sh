#!/usr/bin/env bash
# Construye Chipnotik para AmigaOS 4 o MorphOS y lo deja listo para copiar, en build/SISTEMA/Chipnotik.
#
#   ./construir.sh amigaos4|morphos            todo: tarda unos minutos
#   ./construir.sh amigaos4|morphos enlaza     solo los puentes de bibliotecas/, con el Chipnotik ya compilado
#
# CHIPNOTIK: su código (si no, ../chipnotik). Se usa la versión que dice VERSION, por su etiqueta, u otra que diga CUAL (HEAD, lo último).
# PACTO: el compilador, con los destinos de PowerPC. SQLITE: la carpeta con sqlite3.c y sqlite3.h. NOTO: la de los tipos de letra Noto.
# Los compiladores de cada sistema van en podman, sin red.
set -euo pipefail
R=$(cd "$(dirname "$0")" && pwd); cd "$R"
SIS=${1:?di amigaos4 o morphos}; QUE=${2:-todo}
case $SIS in
    amigaos4) IMG=os4-gcc11; GCC="/opt/ppc-amigaos/bin/ppc-amigaos-gcc"; SUYO="-mcrt=newlib";;
    # mos_fin.h: sin él, los programas en C se quedan colgados al salir.
    morphos) IMG=mos-gcc11; GCC="/gg/bin/ppc-morphos-gcc"; SUYO="-noixemul"; FIN="-include $R/corto/mos_fin.h";;
    *) echo "no conozco $SIS"; exit 1;;
esac
FIN=${FIN:-}; F=$R/build/fuentes-$SIS; S=$R/build/$SIS
caja() { podman run --rm --network none -v "$R:$R" -w "$F" "docker.io/walkero/amigagccondocker:$IMG" "$@"; }

if [ "$QUE" = gcc ]; then
    # Hace de gcc para Pacto: guarda la orden y lo que solo depende de Pacto, para poder repetir solo el final.
    shift 2
    a=()
    for x in "$@"; do
        case $x in
            *.pacto-*/*) cp "$x" "$S/objeto/"; a+=("$S/objeto/${x##*/}");;
            *) a+=("$x");;
        esac
    done
    printf '%s\n' "${a[@]}" > "$S/objeto/orden"
    caja "$GCC" "${a[@]}"
    exit
fi

mkdir -p "$S/objeto" "$F"
if [ "$QUE" = todo ]; then
    rm -rf "$F"; mkdir -p "$F"
    git -C "${CHIPNOTIK:-../chipnotik}" archive "${CUAL:-v$(cat VERSION)}" bibliotecas comun maquinas musica ventana chipnotik.pacto a_wav.pacto | tar x -C "$F"
    # Lo de aquí, encima de lo suyo.
    cp corto/sinte.pacto "$F/bibliotecas/"; cp ventana/* "$F/ventana/"; cp chipnotik.pacto "$F/"
fi
cp bibliotecas/* "$F/bibliotecas/"; cp pacto.toml lanzador.c "$F/"
printf '#define VERSION_AQUI "%s"\n#define DIA_AQUI "%s"\n' "$(cat VERSION)" "$(git log -1 --format=%cd --date=format:%-d.%-m.%Y -- VERSION)" > "$F/bibliotecas/version.h"
mkdir -p "$F/build/sqlite"; cp "${SQLITE:?di dónde está sqlite3.c}"/sqlite3.[ch] "$F/build/sqlite/"
if [ ! -f "$S/objeto/sqlite.o" ]; then
    caja "$GCC" $SUYO -std=gnu17 -O2 -w -DSQLITE_OS_OTHER=1 -DSQLITE_THREADSAFE=0 -DSQLITE_TEMP_STORE=3 -DSQLITE_OMIT_LOAD_EXTENSION \
        -DSQLITE_DQS=0 -c build/sqlite/sqlite3.c -o "$S/objeto/sqlite.o"
fi
cp "$S/objeto/sqlite.o" "$F/build/sqlite/$SIS.o"
if [ "$QUE" = todo ]; then
    (cd "$F"; PACTO_GCC_PPC="$R/construir.sh $SIS gcc" "${PACTO:-pacto}" build chipnotik.pacto --target "$SIS" -o "$S/chipnotik")
else
    mapfile -t a < "$S/objeto/orden"
    caja "$GCC" "${a[@]}"
fi
caja "$GCC" $SUYO $FIN -std=gnu17 -O2 -Wall -Wextra -Wno-pointer-sign -Wno-deprecated-declarations -Ibibliotecas lanzador.c -o build/lanzador
D=$S/Chipnotik
rm -rf "$D"; mkdir -p "$D/programa/letras"
cp "$F/build/lanzador" "$D/Chipnotik"
cp "$S/chipnotik" "$D/programa/"
for l in NotoSans-Regular NotoSans-Bold NotoSansMono-Regular; do cp "${NOTO:-/usr/share/fonts/noto}/$l.ttf" "$D/programa/letras/"; done
ls -lR "$D"
