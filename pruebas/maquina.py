#!/usr/bin/env python3
"""Compara el sonido de a_wav en un AmigaOS 4 o un MorphOS emulado con el del a_wav nativo de Linux.

    pruebas/maquina.py aos4|mos lista.txt MÚSICA [--segundos 5] [--exe build/aos4/a_wav] [--estropea SEMILLA]

Arranca la máquina en QEMU (pegasos2), sin ventana y sin tocar su disco, le mete en un CD el programa y las canciones, las
toca una a una y suma el WAV allí mismo (pruebas/suma.c, con el compilador de cada sistema): si la suma es la del WAV de
aquí, el sonido es igual muestra a muestra. Si no, trae el WAV y dice en qué se diferencia.

El disco de cada sistema lo pone quien lo tenga: tiene que arrancar solo y con un agente que escuche en el puerto 7777, con
estas órdenes: "PUT ruta bytes" y los datos, "RUN segundos orden", "GET ruta"; contesta "OK bytes [código]" y los datos.
    AOS4_DISCO, AOS4_ROM (la del Pegasos II)      MOS_DISCO, MOS_NUCLEO (el boot.img de su CD)
PUERTO: el de este PC que da al agente; si no, 18741 y 18742. DEJA=1 no apaga la máquina al acabar."""
import argparse
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import compara

R = Path(__file__).resolve().parent.parent


def suma(d):
    """La de suma.c: FNV-1a de 64 bits"""
    h = 0xCBF29CE484222325
    for b in d:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016x} {len(d)}"


class Maquina:
    def __init__(self, sistema, tmp, iso, vivo=False):
        """Con `vivo`, lleva tarjeta de sonido, y ratón, teclado y pantalla por el monitor de QEMU, en tmp/monitor"""
        self.sistema = sistema
        self.puerto = int(os.environ.get("PUERTO", {"aos4": 18741, "mos": 18742}[sistema]))
        e = os.environ
        cambios = tmp / "cambios.qcow2"
        disco = Path(e["AOS4_DISCO" if sistema == "aos4" else "MOS_DISCO"]).resolve()
        clase = "qcow2" if disco.suffix == ".qcow2" else "raw"
        subprocess.run(["qemu-img", "create", "-q", "-f", "qcow2", "-F", clase, "-b", str(disco), str(cambios)], check=True)
        comun = ["qemu-system-ppc", "-m", "1024", "-rtc", "base=localtime", "-vga", "none", "-display", "none", "-monitor", f"unix:{tmp}/monitor,server,nowait" if vivo else "none",
                 "-drive", f"if=none,id=hd,file={cambios},format=qcow2", "-device", "ide-hd,drive=hd,bus=ide.0",
                 "-drive", f"if=none,id=cd,media=cdrom,readonly=on,format=raw,file={iso}", "-device", "ide-cd,drive=cd,bus=ide.1",
                 "-device", "rtl8139,netdev=n", "-netdev", f"user,id=n,hostfwd=tcp:127.0.0.1:{self.puerto}-:7777"]
        placa = "pegasos2"
        if vivo:
            placa += ",audiodev=son"
            comun += ["-audiodev", "none,id=son", *os.environ.get("QEMU_MAS", "").split()]
        self.serie = tmp / "serie.sock"
        if sistema == "aos4":
            mas = ["-M", placa, "-cpu", "7447", "-bios", e["AOS4_ROM"], "-device", "sm501",
                   "-chardev", f"socket,id=s,path={self.serie},server=on,wait=off", "-serial", "chardev:s"]
        else:
            mas = ["-M", placa, "-device", "ati-vga,guest_hwcursor=true,romfile=", "-kernel", e["MOS_NUCLEO"], "-serial", "null"]
        self.p = subprocess.Popen(comun + mas, stdin=subprocess.DEVNULL, stdout=open(tmp / "qemu.log", "wb"), stderr=subprocess.STDOUT)
        if sistema == "aos4":
            self.firmware()

    def firmware(self):
        """El del Pegasos II cuenta unos segundos antes de arrancar: una tecla lo para, y se le dice de qué disco"""
        for _ in range(50):
            if self.serie.exists():
                break
            time.sleep(0.1)
        with socket.socket(socket.AF_UNIX) as s:
            s.connect(str(self.serie))
            s.settimeout(0.2)
            log, tecla, fin = b"", False, time.time() + 40
            while time.time() < fin and not re.search(rb"ok\s*$", log[-40:]):
                try:
                    log += s.recv(65536)
                except socket.timeout:
                    pass
                if b"autoboot" in log and not tecla:
                    s.sendall(b" ")
                    tecla = True
            s.sendall(b"boot hd:0 amigaboot.of\r")
            time.sleep(1)

    def conecta(self, espera=150):
        fin = time.time() + espera
        while True:
            try:
                self.s = socket.create_connection(("127.0.0.1", self.puerto), timeout=5)
                self.f = self.s.makefile("rb")
                self.put("RAM:hola", b"hola")
                self.s.settimeout(700)
                return
            except OSError:
                if time.time() > fin or self.p.poll() is not None:
                    raise
                time.sleep(1)

    def _resp(self):
        cab = self.f.readline().decode("latin-1").split()
        if not cab:
            raise OSError("el agente no contesta")
        if cab[0] != "OK":
            return None, []
        return self.f.read(int(cab[1])), cab[2:]

    def put(self, ruta, d):
        self.s.sendall(f"PUT {ruta} {len(d)}\n".encode("latin-1") + d)
        return self._resp()[0] is not None

    def get(self, ruta):
        self.s.sendall(f"GET {ruta}\n".encode("latin-1"))
        return self._resp()[0]

    def run(self, orden, tiempo=20):
        self.s.sendall(f"RUN {tiempo} {orden}\n".encode("latin-1"))
        self.s.settimeout(tiempo + 20)                   # (si pasa, el que no contesta es el agente, o la máquina entera)
        d, mas = self._resp()
        return (int(mas[0]) if mas else -998), (d or b"").decode("latin-1")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("sistema", choices=["aos4", "mos"])
    ap.add_argument("lista", type=Path)
    ap.add_argument("musica", type=Path)
    ap.add_argument("--exe", type=Path)
    ap.add_argument("--segundos", type=int, default=5)
    ap.add_argument("--estropea", type=int)
    ap.add_argument("--todo", action="store_true", help="dice cada canción, aunque salga igual")
    ap.add_argument("--tiempo", type=int, default=120)
    a = ap.parse_args()
    exe = a.exe or R / "build" / a.sistema / "a_wav"
    canciones = [x for x in a.lista.read_text().splitlines() if x]
    iguales = malas = callan = 0
    with tempfile.TemporaryDirectory(dir=R / "build") as tmp:
        tmp = Path(tmp)
        cd = tmp / "cd"
        (cd / "m").mkdir(parents=True)
        shutil.copy(exe, cd / "a_wav")
        shutil.copy(R / "build" / a.sistema / "suma", cd / "suma")
        # Cada canción, con su carpeta: algunas son dos ficheros. Las carpetas grandes, solo con lo que se llama parecido.
        for i, c in enumerate(canciones):
            f = a.musica / c
            hermanos = [x for x in f.parent.iterdir() if x.is_file() and x.stat().st_size < 3_000_000 and x.name.isascii()]
            if len(hermanos) > 30:
                trozos = {t.lower() for t in f.name.split(".") if len(t) > 3} | {f.stem.lower()}
                hermanos = [x for x in hermanos if x == f or any(t in x.name.lower() for t in trozos)][:30]
            (cd / f"m/{i}").mkdir()
            for x in {f, *hermanos}:
                shutil.copy(x, cd / f"m/{i}" / x.name)
            if a.estropea is not None:
                compara.estropea(f, cd / f"m/{i}", a.estropea)
            (cd / f"m/{i}.txt").write_bytes(f"m/{i}/{f.name}\n{a.segundos}\nx.wav\n\n0\n".encode())
        subprocess.run(["xorriso", "-as", "mkisofs", "-quiet", "-R", "-J", "-joliet-long", "-V", "CORTO", "-o", str(tmp / "cd.iso"), str(cd)],
                       check=True, capture_output=True)
        t0 = time.time()
        m = Maquina(a.sistema, tmp, tmp / "cd.iso")
        try:
            m.conecta()
            print(f"{a.sistema} en marcha a los {time.time() - t0:.0f} s", flush=True)
            for _ in range(40):
                if m.run("C:List CORTO: QUICK")[0] == 0:
                    break
                time.sleep(1)
            for o in ("C:MakeDir RAM:p RAM:p/m", "C:Copy CORTO:a_wav RAM:p/a_wav", "C:Copy CORTO:suma RAM:p/suma", "C:Protect RAM:p/a_wav +rwed",
                      "C:Protect RAM:p/suma +rwed"):
                rc, d = m.run(o, 60)
                if rc:
                    sys.exit(f"{o}: {rc} {d}")
            for i, c in enumerate(canciones):
                # (en la máquina solo están esta canción y su carpeta, como en la llave de disco del programa)
                guion = (f"FailAt 1000\nCD RAM:p\nC:Copy CORTO:m/{i} RAM:p/m/{i} ALL QUIET\nC:Copy CORTO:m/{i}.txt RAM:p/orden QUIET\n"
                         "a_wav <orden\nIF EXISTS x.wav\nsuma x.wav\nENDIF\n")
                m.put("RAM:guion", guion.encode())
                t = time.time()
                _, d = m.run("C:Execute RAM:guion", a.tiempo)
                t = time.time() - t
                aqui, dice, _ = compara.toca(compara.NATIVO, cd / "m", f"{i}/{Path(c).name}", a.segundos)
                allí = [x.strip() for x in d.replace("\r", "").split("\n") if x.strip()]
                bien = bool(allí) and allí[-1] == suma(aqui) if aqui else not re.search(r"^[0-9a-f]{16} \d+$", d, re.M)
                # (sin WAV, lo que diga va por la salida de errores, que aquí no se ve)
                if bien and (aqui is None or len(allí) == 2 and allí[0].encode("latin-1") == dice.encode()):
                    iguales += 1
                    callan += aqui is None
                else:
                    malas += 1
                    print(f"DISTINTO  {c} ({t:.0f} s)\n    aquí: {dice[-200:]} {suma(aqui) if aqui else ''}\n    allí: {' / '.join(allí)[-300:]}", flush=True)
                    w = None if bien or not aqui else m.get("RAM:p/x.wav")
                    if w and len(w) == len(aqui):
                        dif = [abs(x - y) for x, y in zip(compara.muestras(aqui), compara.muestras(w))]
                        print(f"    {sum(x > 0 for x in dif)} muestras de {len(dif)}, la que más {max(dif)}", flush=True)
                if a.todo:
                    print(f"  {i} {c}: {t:.0f} s {' / '.join(allí)}", flush=True)
                if i % 10 == 9:
                    print(f"  {i + 1} de {len(canciones)}: {iguales} iguales, a los {time.time() - t0:.0f} s", flush=True)
                m.run("C:Delete RAM:p/m RAM:p/x.wav RAM:p/orden ALL QUIET", 30)
                m.run("C:MakeDir RAM:p/m")
            print(f"{a.sistema}: {iguales} iguales ({callan} de ellas fallan aquí y allí), {malas} distintas, de {a.segundos} s cada una, en {time.time() - t0:.0f} s", flush=True)
            if os.environ.get("DEJA"):
                print("sigue en marcha: Intro para apagarla")
                input()
        finally:
            m.p.terminate()
            m.p.wait()
    return 1 if malas else 0


if __name__ == "__main__":
    sys.exit(main())
