#!/usr/bin/env bash
# Construye Chipnotik para AmigaOS 4 o MorphOS y lo deja listo para copiar, en build/SISTEMA/Chipnotik.
#
#   ./construir.sh amigaos4|morphos            todo: tarda unos minutos
#   ./construir.sh amigaos4|morphos enlaza     solo los puentes de bibliotecas/, con el Chipnotik ya compilado
#
# CHIPNOTIK: su código (si no, ../chipnotik). Se usa lo que tenga guardado en git, no lo que esté a medias.
# PACTO: el compilador, con los destinos de PowerPC. SQLITE: la carpeta con sqlite3.c y sqlite3.h. NOTO: la de los tipos de letra Noto.
# Los compiladores de cada sistema van en podman, sin red.
set -euo pipefail
R=$(cd "$(dirname "$0")" && pwd); cd "$R"
SIS=${1:?di amigaos4 o morphos}; QUE=${2:-todo}
case $SIS in
    amigaos4) IMG=os4-gcc11; GCC="/opt/ppc-amigaos/bin/ppc-amigaos-gcc"; SUYO="-mcrt=newlib";;
    morphos) IMG=mos-gcc11; GCC="/gg/bin/ppc-morphos-gcc"; SUYO="-noixemul";;
    *) echo "no conozco $SIS"; exit 1;;
esac
F=$R/build/fuentes-$SIS; S=$R/build/$SIS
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
    git -C "${CHIPNOTIK:-../chipnotik}" archive HEAD bibliotecas comun maquinas musica ventana chipnotik.pacto a_wav.pacto | tar x -C "$F"
    cp corto/sinte.pacto "$F/bibliotecas/"
fi
cp bibliotecas/* "$F/bibliotecas/"; cp pacto.toml "$F/"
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
rm -rf "$S/Chipnotik"; mkdir -p "$S/Chipnotik/letras"
cp "$S/chipnotik" "$S/Chipnotik/Chipnotik"
for l in NotoSans-Regular NotoSans-Bold NotoSansMono-Regular; do cp "${NOTO:-/usr/share/fonts/noto}/$l.ttf" "$S/Chipnotik/letras/"; done
ls -l "$S/Chipnotik"
