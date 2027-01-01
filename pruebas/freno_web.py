#!/usr/bin/env python3
"""La web de mentira de pruebas/freno.c: freno_web.py PUERTO REGISTRO SEGUNDOS

En PUERTO hace de web de Chipnotik y en el siguiente, de archivo de la música. Contesta con el número que se le pide en el camino, y con
"Retry-After" si lleva ra=. Al acabar dice si a alguien se le ha pedido lo que no tocaba, o con otro nombre."""
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qsl, urlsplit

puerto, registro, segundos = int(sys.argv[1]), open(sys.argv[2], "w", buffering=1), int(sys.argv[3])
visto = []


class Web(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        que = (self.server.server_port - puerto, self.path, self.headers.get("User-Agent", ""))
        visto.append(que)
        print(*que, file=registro)
        u = urlsplit(self.path)
        n = u.path[1:]
        self.send_response(int(n) if n.isdigit() else 200)
        ra = dict(parse_qsl(u.query)).get("ra")
        if ra:
            self.send_header("Retry-After", ra)
        self.send_header("Content-Length", "2")
        self.end_headers()
        self.wfile.write(b"ok")


for i in (0, 1):
    threading.Thread(target=ThreadingHTTPServer(("127.0.0.1", puerto + i), Web).serve_forever, daemon=True).start()
fin = time.time() + segundos
while time.time() < fin and not any("ra=" in v[1] for v in visto):
    time.sleep(0.2)
time.sleep(1)
mal = [v for v in visto if "calla" in v[1] or (v[2] != "Chipnotik" if v[0] == 0 else not (v[2].startswith("Chipnotik (") and v[2].endswith("; +https://chipnotik.freemem.space)")))]
print(len(visto), "peticiones,", "MAL: " + repr(mal) if mal or not visto else "bien", file=registro)
