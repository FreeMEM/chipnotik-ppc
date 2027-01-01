#!/usr/bin/env bash
# Cuánto procesador gasta una canción en PowerPC: millones de instrucciones por cada segundo de música, y las funciones que más gastan.
#
#     pruebas/gasta.sh PROGRAMA CARPETA CANCIÓN [DESDE HASTA]
#
# PROGRAMA es a_wav.pacto, de Chipnotik, compilado con --target powerpc. La canción va por su ruta desde CARPETA. Se toca dos veces, hasta el
# segundo DESDE y hasta HASTA (2 y 4 si no se dice), y se restan: así no cuenta lo que tarda en abrirse.
set -euo pipefail
AQUI=$(cd "$(dirname "$0")" && pwd); p=$(realpath "$1"); raiz=$(realpath "$2"); a=${4:-2} b=${5:-4}
t=$(mktemp -d -p "$raiz"); trap 'rm -rf "$t"' EXIT
gcc -O2 -shared -fPIC $(pkg-config --cflags glib-2.0) "$AQUI/cuenta.c" -o "$t/cuenta.so"
for s in "$a" "$b"; do
    printf '%s\n%s\n%s\n' "$3" "$s" "${t#"$raiz"/}/w.wav" | CUENTA=$t/$s qemu-ppc -cpu 440epb -plugin "$t/cuenta.so" "$p" --root "$raiz" > "$t/dice" 2>&1 || { cat "$t/dice"; exit 1; }
done
python3 -I - "$t/$a" "$t/$b" $((b - a)) <<'P'
import sys


def lee(ruta):
    filas = open(ruta).read().splitlines()
    return [int(x) for x in filas[0].split()[1:]], {n: int(v) for v, n in (x.split(" ", 1) for x in filas[1:])}


(ta, fa), (tb, fb) = lee(sys.argv[1]), lee(sys.argv[2])
s = int(sys.argv[3]) * 1e6
total = (tb[0] - ta[0]) / s
print(f"{total:.0f} millones por segundo, {(tb[1] - ta[1]) / s / total:.0%} de decimales")
for v, n in sorted(((v - fa.get(n, 0)) / s, n) for n, v in fb.items())[:-9:-1]:
    print(f"{v:8.1f}  {v / total:4.0%}  {n}")
P
