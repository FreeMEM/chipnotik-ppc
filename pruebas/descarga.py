#!/usr/bin/env python3
"""Prueba bibliotecas/descarga.c, lo que habla con la web, contra servidores que se portan mal. En Linux y con AddressSanitizer.

    pruebas/descarga.py [CUÁNTAS]        cuántas respuestas estropeadas al azar, además de las escritas a mano (300)

Se hace una autoridad de mentira, y con ella certificados buenos y malos. Nada sale de este ordenador."""
import os
import random
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

R = Path(__file__).resolve().parent.parent
BIEN, NO_ESTA, FALLA, NO_VALE, NIEGA, CALMA = 1, 2, 3, 4, 5, 6
LLAVE = "abcdefghijklmnopqrstuvwxyz0123456789ABCD"


def openssl(*a):
    subprocess.run(["openssl", *a], check=True, capture_output=True)


def certificados(d):
    """La autoridad, y un certificado por cada manera de estar mal"""
    openssl("req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-keyout", d / "ca.key", "-out", d / "ca.pem", "-days", "30", "-subj", "/CN=Autoridad de prueba")
    for n, nombre, fechas in (("bueno", "localhost", ()), ("otro", "otra.example", ()), ("viejo", "localhost", ("-not_before", "20200101000000Z", "-not_after", "20210101000000Z")),
                              ("futuro", "localhost", ("-not_before", "20400101000000Z", "-not_after", "20410101000000Z"))):
        (d / "ext").write_text(f"subjectAltName=DNS:{nombre}\n")
        openssl("req", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-keyout", d / f"{n}.key", "-out", d / f"{n}.csr", "-subj", f"/CN={nombre}")
        openssl("x509", "-req", "-in", d / f"{n}.csr", "-CA", d / "ca.pem", "-CAkey", d / "ca.key", "-out", d / f"{n}.pem", "-extfile", d / "ext", *(fechas or ("-days", "30")))
    openssl("req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-keyout", d / "suelto.key", "-out", d / "suelto.pem", "-days", "30", "-subj", "/CN=localhost",
            "-addext", "subjectAltName=DNS:localhost")


class Servidor:
    """Contesta siempre lo mismo, a trozos si se pide. `corta`: cuelga sin despedirse."""

    def __init__(self, contesta, cert=None, corta=False, trozo=0, version=None, otras=()):
        self.s = socket.create_server(("127.0.0.1", 0))
        self.puerto = self.s.getsockname()[1]
        self.contesta, self.corta, self.trozo, self.pedido, self.otras = contesta, corta, trozo, [], list(otras)
        self.c = None
        if cert:
            self.c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            self.c.load_cert_chain(f"{cert}.pem", f"{cert}.key")
            if version:
                self.c.minimum_version = self.c.maximum_version = version
        threading.Thread(target=self.sirve, daemon=True).start()

    def sirve(self):
        while True:
            try:
                k, _ = self.s.accept()
            except OSError:
                return
            try:
                if self.c:
                    k = self.c.wrap_socket(k, server_side=True, suppress_ragged_eofs=True)
                d = b""
                while b"\r\n\r\n" not in d:
                    x = k.recv(4096)
                    if not x:
                        break
                    d += x
                cab, _, cuerpo = d.partition(b"\r\n\r\n")
                falta = next((int(x[15:]) for x in cab.split(b"\r\n") if x.lower().startswith(b"content-length:")), 0) - len(cuerpo)
                while falta > 0 and (x := k.recv(4096)):
                    d += x
                    falta -= len(x)
                self.pedido.append(d)
                r = self.otras.pop(0) if self.otras else self.contesta
                for i in range(0, len(r), self.trozo or max(len(r), 1)):
                    k.sendall(r[i:i + (self.trozo or len(r))])
                    if self.trozo:
                        time.sleep(0.001)
                if self.c and not self.corta:
                    k.settimeout(2)
                    k.unwrap()
            except (OSError, ssl.SSLError):
                pass
            finally:
                k.close()

    def cierra(self):
        self.s.close()


def main():
    cuantas = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        exe = t / "descarga"
        subprocess.run(["gcc", "-std=gnu17", "-g", "-O1", "-Wall", "-Wextra", "-Wno-unused-value", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-DPRUEBA",
                        "-o", exe, R / "pruebas/descarga.c", R / "bibliotecas/descarga.c", "-lssl", "-lcrypto"], check=True)
        certificados(t)
        mal = hechas = 0

        def prueba(que, espera, da, contesta=b"", url="https://localhost:{}/x", tope=1000, dice="", con_ca=True, http=False, reloj=(), llave=None, cuerpo=None, quien=None, **mas):
            nonlocal mal, hechas
            cert = mas.pop("cert", "bueno")
            s = Servidor(contesta, None if http else t / cert, **mas)
            r = subprocess.run([exe, url.format(s.puerto), str(tope), *(["http"] if http else [])], capture_output=True, timeout=90,
                               env={**os.environ, **dict(reloj), "SSL_CERT_FILE": str(t / "ca.pem") if con_ca else "/nada", "SSL_CERT_DIR": "/nada",
                                    **({"LLAVE": llave} if llave is not None else {}), **({"CUERPO": cuerpo} if cuerpo is not None else {}), **({"QUIEN": quien} if quien else {})})
            s.cierra()
            hechas += 1
            motivo = r.stderr.decode("utf-8", "replace")
            vale = r.returncode == espera if espera else r.returncode in (1, 2, 3, 4, 5, 6)
            if not vale or (da is not None and r.stdout != da) or dice not in motivo or (espera == FALLA and not motivo):
                mal += 1
                print(f"MAL  {que}: da {r.returncode}, {r.stdout[:60]!r}, {motivo[-600:]!r}")
            return s

        ok = b"HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\nhola"
        s = prueba("lo normal", BIEN, b"hola", ok)
        assert s.pedido[0].startswith(b"GET /x HTTP/1.1\r\nHost: localhost:") and b"\r\nUser-Agent: Chipnotik\r\n" in s.pedido[0], s.pedido
        prueba("con TLS 1.2", BIEN, b"hola", ok, version=ssl.TLSVersion.TLSv1_2)
        prueba("byte a byte", BIEN, b"hola", ok, trozo=1)
        prueba("mientras el reloj se pone en hora", BIEN, b"hola", ok, trozo=1, reloj={"RELOJ_ATRAS": "1"}.items())
        prueba("a trozos", BIEN, b"hola que tal", b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nhola\r\n8;a=b\r\n que tal\r\n0\r\n\r\n")
        prueba("hasta que cuelga", BIEN, b"hola", b"HTTP/1.0 200 OK\r\n\r\nhola")
        prueba("vacía", BIEN, b"", b"HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n")
        prueba("un aviso antes", BIEN, b"hola", b"HTTP/1.1 103 Early Hints\r\nLink: x\r\n\r\n" + ok)
        prueba("no está", NO_ESTA, b"", b"HTTP/1.1 404 Not Found\r\nContent-Length: 3\r\n\r\nno.")
        prueba("grande y justa", BIEN, b"a" * 300000, b"HTTP/1.1 200 OK\r\nContent-Length: 300000\r\n\r\n" + b"a" * 300000, tope=300000)
        prueba("a otro sitio de la misma máquina", BIEN, b"hola", ok, otras=[b"HTTP/1.1 302 Found\r\nLocation: /y\r\nContent-Length: 0\r\n\r\n"])
        # Sin cifrar, solo si se dice
        prueba("http, para probar", BIEN, b"hola", ok, url="http://localhost:{}/x", http=True)
        prueba("http sin permiso", FALLA, b"", ok, url="http://localhost:{}/x")
        prueba("de https a http", FALLA, b"", b"HTTP/1.1 301 Moved\r\nLocation: http://localhost/x\r\nContent-Length: 0\r\n\r\n")
        prueba("vueltas y vueltas", FALLA, b"", b"HTTP/1.1 301 Moved\r\nLocation: /x\r\nContent-Length: 0\r\n\r\n", dice="de un sitio a otro")
        # El certificado
        prueba("de otra máquina", FALLA, b"", ok, cert="otro", dice="no es localhost")
        prueba("caducado", FALLA, b"", ok, cert="viejo", dice="reloj")
        prueba("de mañana", FALLA, b"", ok, cert="futuro", dice="reloj")
        prueba("firmado por nadie", FALLA, b"", ok, cert="suelto", dice="no sé si es")
        prueba("sin autoridades", FALLA, b"", ok, con_ca=False, dice="no sé si es")
        s = prueba("no se le pide nada a quien no es", FALLA, b"", ok, cert="otro")
        assert not any(s.pedido), s.pedido
        # Cortadas, o que mienten
        prueba("cortada", FALLA, b"", ok[:-1])
        prueba("cortada sin despedirse", FALLA, b"", ok[:-1], corta=True)
        prueba("sin largo y sin despedirse", FALLA, b"", b"HTTP/1.1 200 OK\r\n\r\nhola", corta=True)
        prueba("trozos sin acabar", FALLA, b"", b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nhola\r\n")
        prueba("más de lo que cabe", FALLA, b"", b"HTTP/1.1 200 OK\r\nContent-Length: 1001\r\n\r\n" + b"a" * 1001)
        prueba("más de lo que cabe, a trozos", FALLA, b"", b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n" + b"100\r\n" + b"a" * 256 + b"\r\n" + (b"100\r\n" + b"a" * 256 + b"\r\n") * 9)
        prueba("más de lo que cabe, sin decirlo", FALLA, b"", b"HTTP/1.1 200 OK\r\n\r\n" + b"a" * 5000)
        for que, c in (("largo negativo", b"Content-Length: -1"), ("largo enorme", b"Content-Length: 99999999999999999999999"), ("dos largos", b"Content-Length: 4\r\nContent-Length: 5"),
                       ("largo con letras", b"Content-Length: 4x"), ("largo y trozos", b"Content-Length: 4\r\nTransfer-Encoding: chunked"), ("comprimida", b"Content-Encoding: gzip\r\nContent-Length: 4"),
                       ("otra forma de mandar", b"Transfer-Encoding: gzip, chunked"), ("un cero", b"X: a\0b\r\nContent-Length: 4")):
            prueba(que, FALLA, b"", b"HTTP/1.1 200 OK\r\n" + c + b"\r\n\r\nhola")
        for que, c in (("trozo enorme", b"FFFFFFFF\r\nhola"), ("trozo larguísimo", b"0000000004\r\nhola\r\n0\r\n\r\n"), ("trozo con letras", b"zz\r\nhola"), ("trozo mal cerrado", b"4\r\nholaXX4\r\nhola\r\n0\r\n\r\n")):
            prueba(que, FALLA, b"", b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n" + c)
        for que, c in (("nada", b""), ("otra cosa", b"SSH-2.0-OpenSSH\r\n"), ("un número raro", b"HTTP/1.1 2x0 OK\r\n\r\n"), ("una cabecera sin fin", b"HTTP/1.1 200 OK\r\nX: " + b"a" * 9000 + b"\r\n\r\n"),
                       ("cabeceras sin fin", b"HTTP/1.1 200 OK\r\n" + b"X: aaaaaaaaaaaaaaaaaaaa\r\n" * 5000 + b"\r\n"), ("avisos sin fin", b"HTTP/1.1 100 Continue\r\n\r\n" * 9000)):
            prueba(que, FALLA, b"", c)
        for u in ("https://localhost:{}@x/", "https://local host:{}/", "https://localhost:{}/a b", "https://localhost:{}/ñ", "file:///etc/passwd", "https:///x", "https://localhost:99999/", "https://-x:{}/",
                  "https://" + "a" * 200 + ":{}/", "https://localhost:{}/" + "a" * 2500):
            prueba(u[:40], FALLA, b"", ok, url=u, dice="no vale")
        for u in ("//otra.example/x", "https://a b/", "javascript:x", "", "https://localhost:{}@x/"):
            prueba(f"mandado a {u!r}", FALLA, b"", b"HTTP/1.1 301 Moved\r\nLocation: " + u.encode() + b"\r\nContent-Length: 0\r\n\r\n")
        # La cuenta: la llave, en su cabecera y a nadie más
        s = prueba("con llave", BIEN, b"hola", ok, llave=LLAVE)
        assert s.pedido[0].startswith(b"GET /x HTTP/1.1\r\n") and s.pedido[0].count(b"\r\nAuthorization: Bearer " + LLAVE.encode() + b"\r\n") == 1 and s.pedido[0].endswith(b"\r\n\r\n"), s.pedido
        s = prueba("sin llave no hay cabecera", BIEN, b"hola", ok)
        assert b"Authorization" not in s.pedido[0] and b"Content-" not in s.pedido[0], s.pedido
        for cuerpo in ("", "que=morphos", "titulo=" + "%C3%B1" * 2000):
            s = prueba(f"mandando {len(cuerpo)}", BIEN, b"hola", ok, llave=LLAVE, cuerpo=cuerpo)
            cab, _, llega = s.pedido[0].partition(b"\r\n\r\n")
            assert cab.startswith(b"POST /x HTTP/1.1\r\n") and f"\r\nContent-Length: {len(cuerpo)}".encode() in cab and b"\r\nContent-Type: application/x-www-form-urlencoded\r\n" in cab and llega == cuerpo.encode(), s.pedido
        prueba("la llave ya no vale", NO_VALE, b"", b"HTTP/1.1 401 Unauthorized\r\nContent-Length: 3\r\n\r\nno.", llave=LLAVE, dice="ya no reconoce")
        prueba("no está, con llave", NO_ESTA, b"", b"HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n", llave=LLAVE)
        # Que no, o que con más calma
        for que in (400, 403, 410, 422, 451):
            prueba(f"un {que}", NIEGA, b"", f"HTTP/1.1 {que} X\r\nContent-Length: 3\r\n\r\nno.".encode(), dice="dice que no")
        prueba("un 500", FALLA, b"", b"HTTP/1.1 500 X\r\nContent-Length: 3\r\n\r\nno.", dice="no puede atender")
        hoy = b"Date: Fri, 01 Jan 2027 12:30:00 GMT\r\n"
        for que, cab, segundos in (("sin decir cuánto", b"", 0), ("en segundos", b"Retry-After: 90\r\n", 90), ("con espacios", b"retry-after:  90  \r\n", 90),
                                   ("una barbaridad", b"Retry-After: " + b"9" * 400 + b"\r\n", 86400), ("negativo", b"Retry-After: -5\r\n", 0), ("vacío", b"Retry-After:\r\n", 0),
                                   ("con letras", b"Retry-After: manzana\r\n", 0), ("mezclado", b"Retry-After: 90x\r\n", 0),
                                   ("una fecha", b"Retry-After: Fri, 01 Jan 2027 12:40:05 GMT\r\n" + hoy, 605), ("una fecha, del revés", hoy + b"Retry-After: Fri, 01 Jan 2027 12:40:05 GMT\r\n", 605),
                                   ("de un mes a otro", b"Date: Sun, 29 Feb 2032 23:59:00 GMT\r\nRetry-After: Mon, 01 Mar 2032 00:01:00 GMT\r\n", 120),
                                   ("de un año a otro", b"Date: Thu, 31 Dec 2026 23:59:59 GMT\r\nRetry-After: Fri, 01 Jan 2027 00:00:09 GMT\r\n", 10),
                                   ("una fecha pasada", b"Retry-After: Fri, 01 Jan 2027 12:20:00 GMT\r\n" + hoy, 0), ("una fecha lejana", b"Retry-After: Fri, 01 Jan 2100 12:20:00 GMT\r\n" + hoy, 86400),
                                   ("una fecha sola", b"Retry-After: Fri, 01 Jan 2027 12:40:00 GMT\r\n", 0), ("una fecha rara", b"Retry-After: Fri, 41 Xxx 2027 12:40:00 GMT\r\n" + hoy, 0)):
            for n in (429, 503):
                prueba(f"{n}, {que}", CALMA, b"", b"HTTP/1.1 %d X\r\n" % n + cab + b"Content-Length: 0\r\n\r\n", dice=f"más tarde ({segundos})")
        prueba("calma, aunque mande de más", CALMA, b"", b"HTTP/1.1 429 X\r\nRetry-After: 90\r\nContent-Length: 5000\r\n\r\n" + b"x" * 5000, dice="(90)")
        prueba("calma, y se corta", CALMA, b"", b"HTTP/1.1 429 X\r\nRetry-After: 90\r\n", corta=True, dice="(90)")
        prueba("calma, con una cabecera que no vale", CALMA, b"", b"HTTP/1.1 503 X\r\nContent-Length: z\r\n\r\n", dice="más tarde")
        s = prueba("con otro nombre", BIEN, b"hola", ok, quien="Chipnotik (MorphOS; +https://chipnotik.freemem.space)")
        assert b"\r\nUser-Agent: Chipnotik (MorphOS; +https://chipnotik.freemem.space)\r\n" in s.pedido[0], s.pedido
        for que in (301, 302, 303, 307, 308):
            otro = Servidor(ok, t / "bueno")
            for con in ({"llave": LLAVE}, {"cuerpo": "a=b"}, {"llave": LLAVE, "cuerpo": ""}):
                for a in ("/y", f"https://localhost:{otro.puerto}/y"):
                    s = prueba(f"{que} con {'y'.join(con)} a {a[:9]}", FALLA, b"", f"HTTP/1.1 {que} X\r\nLocation: {a}\r\nContent-Length: 0\r\n\r\n".encode(), **con)
                    assert len(s.pedido) == 1 and not otro.pedido, "ha seguido el desvío"
            otro.cierra()
        s = prueba("la llave, a quien no es", FALLA, b"", ok, cert="otro", llave=LLAVE, cuerpo="a=b")
        assert not any(s.pedido), s.pedido
        for mala in ("", "corta", "a" * 19, "a" * 81, LLAVE + "\r\nX: y", LLAVE + " ", "ñ" * 20, "a-b" * 10):
            s = prueba(f"llave {mala[:12]!r}", FALLA, b"", ok, llave=mala, dice="no vale")
            assert not s.pedido, s.pedido
        for justa in ("a" * 20, "a" * 80):
            prueba(f"llave de {len(justa)}", BIEN, b"hola", ok, llave=justa)
        s = prueba("un camino largo y llave", BIEN, b"hola", ok, url="https://localhost:{}/" + "a" * 2390, llave="a" * 80, cuerpo="b" * 16384)
        prueba("mandar demasiado", FALLA, b"", ok, cuerpo="b" * 16385, dice="no vale")
        # Lo que se abre en el navegador
        for vale, caminos in ((True, ("/", "/demo/123", "/conectar", "/conectar?codigo=ABCD-EFGH", "/conectar?codigo=AB12")),
                              (False, ("", "x", "/a?b", "/A", "/conectar?codigo=", "/conectar?codigo=abcd-efgh", "/conectar?codigo=ABCD-EFGH&x=1", "/conectar?codigo=ABCD EFGH", "/conectar?codigo=ABCDEFGHIJKLM",
                                       "/conectar?codigo=ABCD\"", "/conectar?que=ABCD", "/.." , "/ñ", "/" + "a" * 400))):
            for c in caminos:
                hechas += 1
                if (subprocess.run([exe, "pagina", c]).returncode == 0) != vale:
                    mal += 1
                    print(f"MAL  página {c[:60]!r}")
        # Estropeadas al azar: lo que sea menos caerse
        r = random.Random(1)
        base = [ok, b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nX: y\r\n\r\n4\r\nhola\r\nb\r\n que tal es \r\n0\r\n\r\n", b"HTTP/1.1 302 Found\r\nLocation: /y\r\nContent-Length: 0\r\n\r\n"]
        for i in range(cuantas):
            b = bytearray(r.choice(base))
            for _ in range(r.choice((1, 2, 6))):
                q = r.randrange(len(b))
                q2 = r.random()
                if q2 < 0.5:
                    b[q] = r.choice((0, 10, 13, 32, 48, 57, 255, r.randrange(256)))
                elif q2 < 0.75:
                    del b[q:q + r.randrange(1, 6)]
                else:
                    b[q:q] = bytes(b[q:q + r.randrange(1, 40)])
                b = b or bytearray(b"x")
            prueba(f"al azar {i}: {bytes(b)!r}", 0, None, bytes(b), corta=r.random() < 0.3, llave=LLAVE if i % 2 else None, cuerpo="a=b" if i % 4 > 1 else None, http=i % 3 > 0, url="http://localhost:{}/x" if i % 3 else "https://localhost:{}/x")
        print(f"{hechas} respuestas, {mal} mal")
        return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main())
