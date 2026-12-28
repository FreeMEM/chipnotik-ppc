#!/bin/bash
# El camino corto a PowerPC: Pacto -> WebAssembly -> C (wasm2c) -> gcc de cada sistema. Hace a_wav, que pasa una canción a WAV.
#
#   corto/construir.sh fuentes      el WebAssembly y su C, en build/c, desde el código de Chipnotik; y el a_wav nativo de
#                                   aquí, build/a_wav-nativo, con el que se compara
#   corto/construir.sh aos4|mos|linuxppc|anfitrion
#                                   build/SISTEMA/a_wav. linuxppc es PowerPC para Linux: el mismo C, para ejecutarlo con
#                                   qemu-ppc sin arrancar un sistema entero
#
# CHIPNOTIK: el código de Chipnotik. PACTO: su compilador. WABT: la carpeta de wabt (si no, build/herramientas/wabt-*).
# GCC_PPC: el gcc de PowerPC para Linux. A_LA_VEZ: cuántos compiladores a la vez. OPT y OPT_GRANDES: cuánto se optimiza.
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R"
SIS=${1:?di qué: fuentes, aos4, mos, linuxppc o anfitrion}
WABT=${WABT:-$(ls -d "$R"/build/herramientas/wabt-*/ | tail -1)}; WABT=${WABT%/}
CHIPNOTIK=${CHIPNOTIK:-$R/../chipnotik}

if [ "$SIS" = fuentes ]; then
    PACTO=${PACTO:-pacto}
    rm -rf build/fuentes build/c; mkdir -p build/fuentes build/c
    cp -r "$CHIPNOTIK"/{bibliotecas,comun,maquinas,musica,ventana,pacto.toml,a_wav.pacto} build/fuentes/
    cp corto/sinte.pacto build/fuentes/bibliotecas/
    cd build/fuentes
    "$PACTO" build a_wav.pacto --target wasm32-wasip1 -o ../a_wav.wasm & W=$!
    "$PACTO" build a_wav.pacto -o ../a_wav-nativo
    wait $W; cd ../..
    "$WABT/bin/wasm2c" build/a_wav.wasm -n awav --num-outputs=32 -o build/c/awav.c
    exit
fi

if [ -z "${EN_CONTENEDOR:-}" ]; then
    case $SIS in
        aos4) IMG=docker.io/walkero/amigagccondocker:os4-gcc11;;
        mos) IMG=docker.io/walkero/amigagccondocker:mos-gcc11;;
        *) IMG=;;
    esac
    if [ -n "$IMG" ]; then
        exec podman run --rm --network=none -v "$R:$R" -e EN_CONTENEDOR=1 -e WABT="$WABT" -e A_LA_VEZ -e OPT -e OPT_GRANDES "$IMG" bash "$R/corto/construir.sh" "$SIS"
    fi
fi
case $SIS in
    aos4) PATH=/opt/ppc-amigaos/bin:$PATH; CC="ppc-amigaos-gcc -mcrt=newlib";;
    mos) PATH=/gg/bin:$PATH; CC="ppc-morphos-gcc -noixemul";;
    linuxppc) CC="${GCC_PPC:-powerpc-linux-gnu-gcc} -static";;
    anfitrion) CC=${CC:-gcc};;
    *) echo "no conozco $SIS"; exit 1;;
esac
# -ffp-contract=off: sin él, el PowerPC suma y multiplica de una vez, sin redondear en medio, y el sonido puede no salir igual.
CF="-std=gnu99 -w -fwrapv -fno-strict-aliasing -ffp-contract=off -frounding-math -fsignaling-nans -fno-optimize-sibling-calls
    -DWASM_RT_USE_MMAP=0 -DWASM_RT_MEMCHECK_BOUNDS_CHECK=1 -DWASM_RT_TRAP_HANDLER=corto_fallo -D__thread=
    -I$R/build/c -I$WABT/include -I$WABT/share/wabt/wasm2c -I$R/corto/hueco"
[ "$SIS" = anfitrion ] || CF="$CF -DWABT_BIG_ENDIAN=1"
FIN=; [ "$SIS" != mos ] || FIN="-include $R/corto/mos_fin.h"
B=$R/build/$SIS; mkdir -p "$B"
compila() {                                      # fuente: la compila si es más nueva que su .o. Las enormes, menos optimizadas
    local o=$B/$(basename "$1" .c).o n=${OPT:--O2}
    [ "$o" -nt "$1" ] && return
    [ "$(stat -c %s "$1")" -lt 8000000 ] || n=${OPT_GRANDES:--O1}
    local t0=$SECONDS
    case $1 in *wasi.c) n="$n $FIN";; esac
    $CC $CF $n -c "$1" -o "$o.t" && mv "$o.t" "$o" && echo "$(basename "$1") $n: $((SECONDS - t0)) s"
}
export -f compila; export B CC CF FIN OPT OPT_GRANDES
# Las grandes primero: así no se quedan solas al final.
ls -S build/c/*.c "$WABT"/share/wabt/wasm2c/wasm-rt-impl.c corto/{memoria,wasi}.c | xargs -P "${A_LA_VEZ:-8}" -I{} bash -c 'compila {}'
$CC "$B"/*.o -o "$B/a_wav" -lm
$CC $FIN -O2 pruebas/suma.c -o "$B/suma"
ls -l "$B/a_wav"
