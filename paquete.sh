#!/usr/bin/env bash
# Hace el paquete de un sistema con lo que ha dejado construir.sh: build/chipnotik-VERSIÓN-SISTEMA.lha, con sus iconos, textos y
# licencias, y la ficha que leen Hangar y Aminet, que también queda al lado: build/chipnotik-VERSIÓN-SISTEMA.readme.
#
#   ./paquete.sh amigaos4|morphos
#
# Necesita rsvg-convert e ImageMagick para los iconos. El archivo lo hace el lha del contenedor, y lo comprueba el de aquí si lo hay.
set -euo pipefail
R=$(cd "$(dirname "$0")" && pwd); cd "$R"
SIS=${1:?di amigaos4 o morphos}; V=$(cat VERSION); APARTE=/dev/null
T=$R/build/paquete-$SIS; D=$T/Chipnotik; L=$R/build/chipnotik-$V-$SIS.lha
FICHA=${L%.lha}.readme
case $SIS in
    amigaos4)
        IMG=os4-gcc11; STRIP=/opt/ppc-amigaos/bin/ppc-amigaos-strip
        ARQUITECTURA=ppc-amigaos; PIDE="OS 4.1"
        SISTEMA="AmigaOS 4"; PROBADO="QEMU"; NECESITA="- AmigaOS 4.1 Final Edition, y 256 MB de memoria o más."; NEEDS="- AmigaOS 4.1 Final Edition, and 256 MB of memory or more."
        CIFRADO="AmiSSL 6.1 o posterior, de aminet.net"; CIPHER="AmiSSL 6.1 or later, from aminet.net";;
    morphos)
        IMG=mos-gcc11; STRIP=/gg/bin/ppc-morphos-strip
        ARQUITECTURA=ppc-morphos; PIDE="MorphOS 3.20"
        SISTEMA="MorphOS"; PROBADO="QEMU"; NECESITA="- MorphOS 3.20 o posterior, y 256 MB de memoria o más."; NEEDS="- MorphOS 3.20 or later, and 256 MB of memory or more."
        CIFRADO="la openssl4.library que trae el sistema"; CIPHER="the openssl4.library that comes with the system";;
    *) echo "no conozco $SIS"; exit 1;;
esac
[ -x "build/$SIS/Chipnotik/programa/chipnotik" ] || { echo "falta build/$SIS: ./construir.sh $SIS"; exit 1; }
caja() { podman run --rm --network none -v "$T:$T" -w "$T" "docker.io/walkero/amigagccondocker:$IMG" "$@"; }

rm -rf "$T" "$L" "$FICHA"; mkdir -p "$T"; cp -r "build/$SIS/Chipnotik" "$D"; mkdir "$D/licencias"
caja $STRIP Chipnotik/Chipnotik Chipnotik/programa/chipnotik

# Los textos, en Latin-1: MultiView no lee UTF-8. Lo que solo es de un sistema va en paquete/SISTEMA.es y .en.
escribe() {  # de dónde, a dónde, qué necesita, el cifrado, lo propio
    python3 - "$@" <<'P'
import os, sys
from pathlib import Path
de, a, necesita, cifrado, propio = sys.argv[1:]
t = Path(de).read_text()
propio = Path(propio).read_text() if Path(propio).exists() else ""
for k, v in (("VERSION", os.environ["V"]), ("SISTEMA", os.environ["SISTEMA"]), ("PROBADO", os.environ["PROBADO"]), ("NECESITA", necesita), ("CIFRADO", cifrado), ("APARTE\n", propio + "\n")):
    t = t.replace(f"@{k.strip()}@" + ("\n" if k.endswith("\n") else ""), v)
assert "@" not in t, t
Path(a).write_text(t, encoding="latin-1", newline="\n")
P
}
export V SISTEMA PROBADO
escribe paquete/LEEME "$D/LEEME" "$NECESITA" "$CIFRADO" "paquete/$SIS.es"
escribe paquete/README "$D/README" "$NEEDS" "$CIPHER" "paquete/$SIS.en"
# La ficha, y detrás el README sin su título. Un campo que falte o esté mal deja al programa fuera del catálogo: lo mira Hangar.
{ sed "s/@VERSION@/$V/; s/@ARQUITECTURA@/$ARQUITECTURA/; s/@PIDE@/$PIDE/" paquete/ficha.txt; sed 1,3d "$D/README"; } > "$T/Chipnotik.readme"
! grep -q "^[A-Za-z]*: .*@[A-Z]*@" "$T/Chipnotik.readme"; cp "$T/Chipnotik.readme" "$FICHA"
for f in LICENSE-MIT LICENSE-APACHE; do cp $f "$D/licencias/Chipnotik-${f#LICENSE-}"; done
for f in paquete/licencias/*; do
    n=${f##*/}
    # La biblioteca de C de newlib solo va en el de AmigaOS 4.
    [ "$n" = newlib ] && [ "$SIS" != amigaos4 ] && continue
    iconv -f UTF-8 -t LATIN1 "$f" > "$D/licencias/$n"
done
herramientas/iconos.py "$T"

caja lha a1o5q paquete.lha Chipnotik Chipnotik.info Chipnotik.readme
mv "$T/paquete.lha" "$L"
if command -v lha > /dev/null; then
    # Que lo que sale sea lo que ha entrado.
    P=$(mktemp -d); (cd "$P"; lha xq "$L"); diff -r "$P" "$T"; rm -rf "$P"
fi
(cd build; sha256sum "${L##*/}")
command ls -l "$L"
