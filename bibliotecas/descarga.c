// Bajar un fichero por https: la conexión, el cifrado y lo justo de HTTP/1.1. Corre en un proceso aparte, así que solo llama al
// sistema y a la biblioteca de cifrado, nunca a lo de la biblioteca de C que guarda algo entre llamadas.
//
// Nada de lo que llega es de fiar. Se comprueba el certificado, contra las autoridades que trae el sistema y con el nombre de la
// máquina; si no se puede, no se pide nada. Hay tope para todo: lo que ocupa la respuesta, sus cabeceras y lo que tarda. Y una
// respuesta que acaba antes de tiempo no vale. Con la llave de una cuenta, o al mandar algo, no se sigue a otra dirección.
#include "descarga.h"
#include <string.h>

typedef struct Direccion {
    bool cifrada;
    char maquina[128];
    uint16_t puerta;
    const char *camino;                                  // desde la "/", o "" si no hay
} Direccion;

static bool letra(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }

static bool lee_direccion(const char *u, bool sin_cifrar, Direccion *d) {
    size_t n = 0;
    uint32_t p;
    const char *c;
    if (!strncmp(u, "https://", 8)) { d->cifrada = true; u += 8; }
    else if (sin_cifrar && !strncmp(u, "http://", 7)) { d->cifrada = false; u += 7; }
    else return false;
    while (letra(*u) || *u == '.' || *u == '-') { if (n + 1 >= sizeof d->maquina) return false; d->maquina[n++] = *u++; }
    d->maquina[n] = 0;
    if (!n || d->maquina[0] == '.' || d->maquina[0] == '-') return false;
    d->puerta = d->cifrada ? 443 : 80;
    if (*u == ':') {
        for (p = 0, u++, n = 0; *u >= '0' && *u <= '9'; u++, n++) if ((p = p * 10 + (uint32_t)(*u - '0')) > 65535) return false;
        if (!n || !p) return false;
        d->puerta = (uint16_t)p;
    }
    if (*u && *u != '/') return false;
    d->camino = u;
    for (c = u; *c; c++) if (*c <= 32 || *c >= 127 || *c == '#') return false;
    return (size_t)(c - u) < 2400;
}

bool llave_vale(const char *t) {
    size_t n = 0;
    for (; t[n]; n++) if (n == LARGO_LLAVE || !letra(t[n])) return false;
    return n >= 20;
}

// Letras pequeñas, números, guiones y barras. Y la de conectar, con su código: de 4 a 12 letras grandes, números y guiones.
bool pagina_vale(const char *t) {
    static const char conectar[] = "/conectar?codigo=";
    size_t n = sizeof conectar - 1, k = 0;
    if (*t != '/' || strlen(t) > 400) return false;
    if (!strncmp(t, conectar, n)) {
        for (t += n; t[k]; k++) if (!((t[k] >= 'A' && t[k] <= 'Z') || (t[k] >= '0' && t[k] <= '9') || t[k] == '-')) return false;
        return k >= 4 && k <= 12;
    }
    for (; *t; t++) if (!((*t >= 'a' && *t <= 'z') || (*t >= '0' && *t <= '9') || *t == '-' || *t == '/')) return false;
    return true;
}

void borra(void *p, size_t n) { volatile uint8_t *b = p; while (n--) *b++ = 0; }

bool descarga_vale(const char *url, bool sin_cifrar) { Direccion d; return lee_direccion(url, sin_cifrar, &d); }

bool descarga_sitio(const char *url, bool sin_cifrar, char *a, size_t cabe) {
    Direccion d;
    size_t n = 0, i;
    uint32_t p;
    char c[6];
    *a = 0;
    if (!lee_direccion(url, sin_cifrar, &d) || strlen(d.maquina) + 7 > cabe) return false;
    for (i = 0; d.maquina[i]; i++) a[n++] = d.maquina[i] >= 'A' && d.maquina[i] <= 'Z' ? (char)(d.maquina[i] + 32) : d.maquina[i];
    a[n++] = ':';
    for (p = d.puerta, i = 0; p; p /= 10) c[i++] = (char)('0' + p % 10);
    while (i) a[n++] = c[--i];
    a[n] = 0;
    return true;
}

#if defined(__amigaos4__) || defined(__MORPHOS__) || defined(PRUEBA)

#if defined(PRUEBA)
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#define DE_RED(e) (void)(e)
#define MIDE socklen_t
#define DE_CIFRA(e) (void)(e)
#define WaitSelect(n, r, w, x, t, s) select(n, r, w, x, t)
#define IoctlSocket(s, q, p) ioctl(s, q, p)
#define CloseSocket(s) close(s)
#define Errno() errno
#define pide_memoria(n) malloc(n)
#define suelta_memoria(p) free(p)
static uint32_t segundos(void) {
    // Con RELOJ_ATRAS, a la cuarta vez que se mira salta una hora atrás, como al ponerse en hora.
    static int veces;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)t.tv_sec + 100000 - (getenv("RELOJ_ATRAS") && ++veces > 3 ? 3600 : 0);
}
#else

#define __USE_INLINE__
#include <dos/dos.h>
#include <exec/memory.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <sys/errno.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#ifdef __amigaos4__
#include <libraries/amisslmaster.h>
#include <libraries/amissl.h>
#include <proto/amisslmaster.h>
#include <proto/amissl.h>
#include <proto/bsdsocket.h>
// Las llamadas van a la interfaz que se llame así donde se escriben: cada función saca la de su proceso.
#define DE_RED(e) struct SocketIFace *ISocket = (e)->red_i; (void)ISocket
#define DE_CIFRA(e) struct AmiSSLIFace *IAmiSSL = (e)->cifra_i; (void)IAmiSSL
#else
#include <proto/socket.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#define DE_RED(e) struct Library *SocketBase = (e)->red; (void)SocketBase
#define DE_CIFRA(e) (void)(e)
// Sus cabeceras traen pthread.h, que cambia recv y send por otras que miran si hay que acabar el hilo. Aquí no hay hilos de esos.
#define pthread_testcancel() ((void)0)
// Las funciones de OpenSSL preguntan aquí por su biblioteca: es la del proceso que llama, que la deja en su tc_UserData.
struct Library *_fetch_OpenSSL4Base(void) { return ((Enlace *)FindTask(NULL)->tc_UserData)->cifra; }
#endif
#define MIDE LONG
#define pide_memoria(n) AllocVec(n, MEMF_PUBLIC)
#define suelta_memoria(p) FreeVec(p)
static uint32_t segundos(void) {
    struct DateStamp d;
    DateStamp(&d);
    return (uint32_t)d.ds_Days * 86400u + (uint32_t)d.ds_Minute * 60u + (uint32_t)d.ds_Tick / 50u;
}
#endif

enum { CONECTAR = 15, CALLADO = 25, ENTERA = 900 };      // segundos: para conectar, sin que llegue nada, y en total

// Por qué no se ha podido. Sale en una línea de la ventana: con el nombre de la web dentro, 55 letras como mucho.
static int falla(Descarga *d, const char *a, const char *b, const char *c) {
    size_t n = 0;
    const char *t[3];
    int i;
    t[0] = a; t[1] = b; t[2] = c;
    for (i = 0; i < 3; i++) while (t[i] && *t[i] && n + 1 < sizeof d->motivo) d->motivo[n++] = *t[i]++;
    d->motivo[n] = 0;
    return 3;
}

void descarga_suelta(Descarga *d) {
    if (d->d) suelta_memoria(d->d);
    d->d = NULL;
    d->n = d->cabe = 0;
}

static bool guarda(Descarga *d, const uint8_t *b, size_t n) {
    if (n > d->tope - d->n) return false;
    if (d->n + n > d->cabe) {
        size_t c = d->cabe < 16384 ? 32768 : d->cabe * 2;
        uint8_t *q;
        while (c < d->n + n) c *= 2;
        if (c > d->tope) c = d->tope;
        if (!(q = pide_memoria(c))) return false;
        if (d->n) memcpy(q, d->d, d->n);
        if (d->d) suelta_memoria(d->d);
        d->d = q;
        d->cabe = c;
    }
    memcpy(d->d + d->n, b, n);
    d->n += n;
    return true;
}

// --- la conexión, con su cifrado ---

typedef struct Hilo {
    Enlace *e;
    Descarga *d;
    int s;                                               // el enchufe, o -1
    SSL *c;                                              // o NULL, sin cifrar
    BIO *entra, *sale;                                   // de `c`: lo cifrado que ha llegado y lo que hay que mandar
    bool cortado;                                        // el otro lado ha dejado de mandar
    int dice;                                            // el número de la respuesta, en cuanto llega
    uint32_t visto, lleva;                               // la hora de la última vez que se miró, y los segundos que lleva
    uint8_t b[4096];                                     // lo que ha llegado, ya descifrado
    int hay, va;
    uint8_t x[8192];                                     // de paso, para lo cifrado
} Hilo;

// Los segundos que lleva. Al ponerse en hora el reloj puede saltar, y hacia atrás: eso no cuenta. Mientras se
// espera se mira cada cuarto de segundo.
static uint32_t lleva(Hilo *h) {
    uint32_t ahora = segundos(), van = ahora - h->visto;
    h->visto = ahora;
    h->lleva += van > 60 ? 1 : van;
    return h->lleva;
}

// Espera a que se pueda leer (o escribir). Mira cada cuarto de segundo si ya no se quiere.
static bool espera(Hilo *h, bool escribir, uint32_t tope) {
    uint32_t t0 = lleva(h);
    DE_RED(h->e);
    for (;;) {
        fd_set f;
        struct timeval t;
        int r;
        uint32_t ahora = lleva(h);
        if (h->d->deja || ahora - t0 > tope || ahora > ENTERA) return false;
        FD_ZERO(&f);
        FD_SET(h->s, &f);
        t.tv_sec = 0;
        t.tv_usec = 250000;
        r = WaitSelect(h->s + 1, escribir ? NULL : &f, escribir ? &f : NULL, NULL, &t, NULL);
        if (r < 0) return false;                         // (también con Ctrl-C, que es como se le manda acabar)
        if (r > 0) return true;
    }
}

static bool manda(Hilo *h, const uint8_t *p, int n) {
    DE_RED(h->e);
    while (n > 0) {
        int k = (int)send(h->s, (void *)p, (size_t)n, 0);
        if (k > 0) { p += k; n -= k; continue; }
        if (k == 0 || (Errno() != EWOULDBLOCK && Errno() != EAGAIN && Errno() != EINTR)) return false;
        if (!espera(h, true, CALLADO)) return false;
    }
    return true;
}

// Lo siguiente que llegue por el cable: más de 0 bytes, 0 si ha cerrado, -1 si falla.
static int recibe(Hilo *h, uint8_t *p, int n) {
    DE_RED(h->e);
    for (;;) {
        int k = (int)recv(h->s, (void *)p, (size_t)n, 0);
        if (k >= 0) return k;
        if (Errno() != EWOULDBLOCK && Errno() != EAGAIN && Errno() != EINTR) return -1;
        if (!espera(h, false, CALLADO)) return -1;
    }
}

// Manda lo cifrado que haya preparado.
static bool vacia(Hilo *h) {
    int n;
    DE_CIFRA(h->e);
    while ((n = BIO_read(h->sale, h->x, sizeof h->x)) > 0) if (!manda(h, h->x, n)) return false;
    return true;
}

// Trae más de lo cifrado. false si ya no hay nada que hacer.
static bool llena(Hilo *h) {
    int n;
    DE_CIFRA(h->e);
    if (h->cortado) return false;
    n = recibe(h, h->x, sizeof h->x);
    if (n < 0) return false;
    if (n == 0) { h->cortado = true; BIO_set_mem_eof_return(h->entra, 0); return true; }
    return BIO_write(h->entra, h->x, n) == n;
}

// Lo mismo que `recibe`, ya descifrado. 0 solo si el otro lado se ha despedido como es debido.
static int lee(Hilo *h, uint8_t *p, int n) {
    DE_CIFRA(h->e);
    if (!h->c) return recibe(h, p, n);
    for (;;) {
        int r, que;
        ERR_clear_error();
        r = SSL_read(h->c, p, n);
        if (r > 0) return r;
        que = SSL_get_error(h->c, r);
        if (!vacia(h)) return -1;
        if (que == SSL_ERROR_ZERO_RETURN) return 0;
        if (que != SSL_ERROR_WANT_READ || !llena(h)) return -1;
    }
}

static bool escribe(Hilo *h, const char *p, int n) {
    DE_CIFRA(h->e);
    if (!h->c) return manda(h, (const uint8_t *)p, n);
    ERR_clear_error();
    // (con la memoria de por medio, escribir no espera nunca)
    return SSL_write(h->c, p, n) == n && vacia(h);
}

static void cuelga(Hilo *h) {
    DE_RED(h->e);
    DE_CIFRA(h->e);
    if (h->c) SSL_free(h->c);                            // (suelta también `entra` y `sale`)
    if (h->s >= 0) CloseSocket(h->s);
    h->c = NULL;
    h->s = -1;
}

static bool abre_red(Enlace *e, Descarga *d) {
#if defined(PRUEBA)
    (void)e; (void)d;
#else
    if (e->red) return true;
    if (!(e->red = OpenLibrary("bsdsocket.library", 4))) { falla(d, "Este ordenador no tiene la red en marcha", NULL, NULL); return false; }
#ifdef __amigaos4__
    if (!(e->red_i = GetInterface((struct Library *)e->red, "main", 1, NULL))) {
        CloseLibrary((struct Library *)e->red);
        e->red = NULL;
        falla(d, "No puedo usar la red de este ordenador", NULL, NULL);
        return false;
    }
#endif
#endif
    return true;
}

static bool abre_cifrado(Enlace *e, Descarga *d) {
    SSL_CTX *c;
    if (e->reglas) return true;
#if defined(__amigaos4__)
    {
        struct AmiSSLMasterIFace *IAmiSSLMaster;
        struct AmiSSLIFace *IAmiSSL = NULL;
        struct Library *AmiSSLBase = NULL;
        static const char falta[] = "Falta AmiSSL 6.1 o posterior: está en aminet.net";
        if (!(e->maestra = OpenLibrary("amisslmaster.library", AMISSLMASTER_MIN_VERSION))) { falla(d, falta, NULL, NULL); return false; }
        if (!(e->maestra_i = IAmiSSLMaster = (struct AmiSSLMasterIFace *)GetInterface((struct Library *)e->maestra, "main", 1, NULL))
            || OpenAmiSSLTags(AMISSL_CURRENT_VERSION, AmiSSL_UsesOpenSSLStructs, FALSE, AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase, AmiSSL_GetIAmiSSL, (ULONG)&IAmiSSL,
                   AmiSSL_ISocket, (ULONG)e->red_i, AmiSSL_SocketBase, (ULONG)e->red, TAG_DONE)) {
            falla(d, falta, NULL, NULL);
            enlace_cierra(e);
            return false;
        }
        e->cifra = AmiSSLBase;
        e->cifra_i = IAmiSSL;
    }
#elif defined(__MORPHOS__)
    if (!e->cifra && !(e->cifra = OpenLibrary("openssl4.library", 1))) {
        falla(d, "Falta openssl4.library: viene con MorphOS 3.20", NULL, NULL);
        return false;
    }
    OPENSSL_init_ssl(OPENSSL_INIT_SSL_DEFAULT, NULL);
#endif
    {
        DE_CIFRA(e);
#if !defined(PRUEBA)
        // Un poco más de azar, sin decir que lo sea: si la biblioteca no tiene bastante por su cuenta, no se sigue.
        struct { struct DateStamp d; ULONG libre; APTR yo; } azar;
        memset(&azar, 0, sizeof azar);
        DateStamp(&azar.d);
        azar.libre = AvailMem(MEMF_ANY);
        azar.yo = FindTask(NULL);
        RAND_add(&azar, sizeof azar, 0.0);
#endif
        if (RAND_status() != 1 || !(c = SSL_CTX_new(TLS_client_method()))) { falla(d, "No puedo preparar el cifrado de la conexión", NULL, NULL); return false; }
        if (SSL_CTX_set_min_proto_version(c, TLS1_2_VERSION) != 1 || SSL_CTX_set_default_verify_paths(c) != 1) {
            SSL_CTX_free(c);
            falla(d, "No encuentro los certificados para comprobar la web", NULL, NULL);
            return false;
        }
        SSL_CTX_set_verify(c, SSL_VERIFY_PEER, NULL);
        e->reglas = c;
    }
    return true;
}

void enlace_cierra(Enlace *e) {
#if !defined(PRUEBA)
    if (e->reglas || e->cifra_i || e->cifra)
#endif
    {
        DE_CIFRA(e);
        if (e->reglas) SSL_CTX_free((SSL_CTX *)e->reglas);
    }
#if defined(__amigaos4__)
    if (e->maestra_i) {
        struct AmiSSLMasterIFace *IAmiSSLMaster = e->maestra_i;
        if (e->cifra_i) CloseAmiSSL();
        DropInterface((struct Interface *)e->maestra_i);
    }
    if (e->maestra) CloseLibrary((struct Library *)e->maestra);
    if (e->red_i) DropInterface((struct Interface *)e->red_i);
#elif defined(__MORPHOS__)
    if (e->cifra) CloseLibrary((struct Library *)e->cifra);
#endif
#if !defined(PRUEBA)
    if (e->red) CloseLibrary((struct Library *)e->red);
#endif
    memset(e, 0, sizeof *e);
}

static bool conecta(Hilo *h, const Direccion *a) {
    struct hostent *m;
    struct sockaddr_in s;
    int si = 1;
    MIDE mal = 0, n = sizeof mal;
    DE_RED(h->e);
    if (!(m = gethostbyname((char *)a->maquina)) || m->h_addrtype != AF_INET || m->h_length != 4 || !m->h_addr_list[0]) {
        falla(h->d, "¿Hay internet? No encuentro ", a->maquina, NULL);
        return false;
    }
    memset(&s, 0, sizeof s);
    s.sin_family = AF_INET;
    s.sin_port = htons(a->puerta);
    memcpy(&s.sin_addr, m->h_addr_list[0], 4);
    if ((h->s = socket(AF_INET, SOCK_STREAM, 0)) < 0 || IoctlSocket(h->s, FIONBIO, (char *)&si)) { falla(h->d, "No puedo usar la red de este ordenador", NULL, NULL); return false; }
    if (connect(h->s, (struct sockaddr *)&s, sizeof s)) {
        if ((Errno() != EINPROGRESS && Errno() != EWOULDBLOCK) || !espera(h, true, CONECTAR) || getsockopt(h->s, SOL_SOCKET, SO_ERROR, (void *)&mal, (void *)&n) || mal) {
            falla(h->d, a->maquina, " no contesta", NULL);
            return false;
        }
    }
    return true;
}

static bool cifra(Hilo *h, const Direccion *a) {
    DE_CIFRA(h->e);
    X509_VERIFY_PARAM *p;
    long v;
    if (!(h->c = SSL_new((SSL_CTX *)h->e->reglas))) goto mal;
    h->entra = BIO_new(BIO_s_mem());
    h->sale = BIO_new(BIO_s_mem());
    if (!h->entra || !h->sale) { if (h->entra) BIO_free(h->entra); if (h->sale) BIO_free(h->sale); goto mal; }
    BIO_set_mem_eof_return(h->entra, -1);
    BIO_set_mem_eof_return(h->sale, -1);
    SSL_set_bio(h->c, h->entra, h->sale);
    SSL_set_connect_state(h->c);
    SSL_set_verify(h->c, SSL_VERIFY_PEER, NULL);
    p = SSL_get0_param(h->c);
    X509_VERIFY_PARAM_set_hostflags(p, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
    if (X509_VERIFY_PARAM_set1_host(p, a->maquina, 0) != 1 || SSL_set_tlsext_host_name(h->c, a->maquina) != 1) goto mal;
    for (;;) {
        int r, que;
        ERR_clear_error();
        r = SSL_do_handshake(h->c);
        que = r == 1 ? SSL_ERROR_NONE : SSL_get_error(h->c, r);
        if (!vacia(h)) break;
        if (r == 1) {
            // Ya lo ha mirado la biblioteca. Se mira otra vez: un fallo aquí sería no darse cuenta.
            X509 *x = SSL_get1_peer_certificate(h->c);
            bool hay = x != NULL;
            if (x) X509_free(x);
            if (hay && SSL_get_verify_result(h->c) == X509_V_OK) return true;
            break;
        }
        if (que != SSL_ERROR_WANT_READ || !llena(h)) break;
    }
    v = SSL_get_verify_result(h->c);
    if (v == X509_V_ERR_CERT_HAS_EXPIRED || v == X509_V_ERR_CERT_NOT_YET_VALID || v == X509_V_ERR_CRL_HAS_EXPIRED)
        falla(h->d, "¿Va bien el reloj? El certificado no es de esta fecha", NULL, NULL);
    else if (v == X509_V_ERR_HOSTNAME_MISMATCH) falla(h->d, "No me conecto: no es ", a->maquina, NULL);
    else if (v != X509_V_OK) falla(h->d, "No me conecto: no sé si es ", a->maquina, NULL);
    else falla(h->d, a->maquina, " no contesta", NULL);
    return false;
mal:
    falla(h->d, "No puedo preparar el cifrado de la conexión", NULL, NULL);
    return false;
}

// --- HTTP ---

// Un número en cifras, delante de `fin`.
static const char *cifras(char *fin, uint32_t v) {
    *--fin = 0;
    do *--fin = (char)('0' + v % 10); while (v /= 10);
    return fin;
}

static bool pide(Hilo *h, const Direccion *a) {
    char b[3200], puerta[12], largo[12];
    const char *cuerpo = h->d->cuerpo, *llave = h->d->llave, *t[14];
    size_t mide = cuerpo ? strlen(cuerpo) : 0;
    int n = 0, i = 0, k, total;
    bool bien;
    t[i++] = cuerpo ? "POST " : "GET ";
    t[i++] = *a->camino ? a->camino : "/";
    t[i++] = " HTTP/1.1\r\nHost: ";
    t[i++] = a->maquina;
    if (a->puerta != (a->cifrada ? 443 : 80)) { t[i++] = ":"; t[i++] = cifras(puerta + sizeof puerta, a->puerta); }
    t[i++] = "\r\nUser-Agent: ";
    t[i++] = h->d->quien ? h->d->quien : "Chipnotik";
    t[i++] = "\r\nAccept: */*\r\nAccept-Encoding: identity\r\nConnection: close\r\n";
    if (llave) { t[i++] = "Authorization: Bearer "; t[i++] = llave; t[i++] = "\r\n"; }
    for (total = i, i = 0; i < total; i++) {
        k = (int)strlen(t[i]);
        if (n + k > (int)sizeof b - 100) return false;   // (100, para lo que queda por poner)
        memcpy(b + n, t[i], (size_t)k);
        n += k;
    }
    i = 0;
    if (cuerpo) { t[i++] = "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: "; t[i++] = cifras(largo + sizeof largo, (uint32_t)mide); t[i++] = "\r\n"; }
    t[i++] = "\r\n";
    for (total = i, i = 0; i < total; i++) { k = (int)strlen(t[i]); memcpy(b + n, t[i], (size_t)k); n += k; }
    bien = escribe(h, b, n) && (!mide || escribe(h, cuerpo, (int)mide));
    borra(b, sizeof b);
    return bien;
}

// El siguiente byte de la respuesta, o -1.
static int byte(Hilo *h) {
    if (h->va == h->hay) {
        h->va = 0;
        h->hay = lee(h, h->b, sizeof h->b);
        if (h->hay <= 0) { h->hay = 0; return -1; }
    }
    return h->b[h->va++];
}

// Una línea, sin su final. `quedan` son los bytes que pueden ocupar aún las cabeceras. -1 si no llega entera o se pasa.
static int linea(Hilo *h, char *l, size_t cabe, int *quedan) {
    size_t n = 0;
    int c;
    while ((c = byte(h)) != '\n') {
        if (c <= 0 || --*quedan < 0) return -1;          // (un cero en una cabecera tampoco vale)
        if (n + 1 < cabe) l[n++] = (char)c; else return -1;
    }
    if (n && l[n - 1] == '\r') n--;
    l[n] = 0;
    return (int)n;
}

// ¿Empieza la línea por esa cabecera, escrita en minúsculas y con sus dos puntos? Da lo que lleva detrás.
static const char *cabecera(const char *l, const char *nombre) {
    for (; *nombre; l++, nombre++) if ((*l >= 'A' && *l <= 'Z' ? *l + 32 : *l) != *nombre) return NULL;
    while (*l == ' ' || *l == '\t') l++;
    return l;
}

static bool cuerpo(Hilo *h, size_t n) {
    while (n) {
        size_t k;
        if (h->va == h->hay) {
            h->va = 0;
            h->hay = lee(h, h->b, sizeof h->b);
            if (h->hay <= 0) { h->hay = 0; return false; }
        }
        k = (size_t)(h->hay - h->va);
        if (k > n) k = n;
        if (!guarda(h->d, h->b + h->va, k)) return false;
        h->va += (int)k;
        n -= k;
    }
    return true;
}

#define UN_DIA 86400

// Los segundos desde 1970 de una fecha como "Fri, 01 Jan 2027 12:30:00 GMT", la única forma que se usa hoy. 0 si no es una.
static uint32_t fecha(const char *v) {
    static const char meses[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    static const uint8_t donde[] = { 5, 6, 12, 13, 14, 15, 17, 18, 20, 21, 23, 24 };
    uint32_t c[12], dia, mes, ano, a, i;
    if (strlen(v) != 29 || v[3] != ',' || v[4] != ' ' || v[7] != ' ' || v[11] != ' ' || v[16] != ' ' || v[19] != ':' || v[22] != ':' || strcmp(v + 25, " GMT")) return 0;
    for (i = 0; i < 12; i++) { if (v[donde[i]] < '0' || v[donde[i]] > '9') return 0; c[i] = (uint32_t)(v[donde[i]] - '0'); }
    for (mes = 0; mes < 12 && strncmp(v + 8, meses + mes * 3, 3); mes++) ;
    dia = c[0] * 10 + c[1];
    ano = c[2] * 1000 + c[3] * 100 + c[4] * 10 + c[5];
    if (mes == 12 || dia < 1 || dia > 31 || ano < 1970 || ano > 2100 || c[6] * 10 + c[7] > 23 || c[8] > 5 || c[10] > 6) return 0;
    // Con el año empezando en marzo, el día que a veces sobra queda al final.
    a = mes < 2 ? ano - 1 : ano;
    mes = mes < 2 ? mes + 10 : mes - 2;
    dia += a * 365 + a / 4 - a / 100 + a / 400 + (mes * 153 + 2) / 5 - 1;
    return (dia - 719468) * 86400u + (c[6] * 10 + c[7]) * 3600 + (c[8] * 10 + c[9]) * 60 + c[10] * 10 + c[11];
}

// La respuesta: el número que da, o 0 si no vale. Si es de otro sitio, la dirección queda en `otra`.
static int respuesta(Hilo *h, char *otra, size_t cabe) {
    uint32_t dia = 0, vuelve = 0;                        // la fecha de la respuesta, y la de volver si la da así
    char l[4096];
    int quedan = 65536, que, n;
    for (;;) {
        const char *v;
        int64_t largo = -1, x;
        bool trozos = false;
        *otra = 0;
        h->d->espera = dia = vuelve = 0;
        if ((n = linea(h, l, sizeof l, &quedan)) < 12 || strncmp(l, "HTTP/1.", 7) || l[8] != ' ') return 0;
        for (que = 0, n = 9; n < 12; n++) { if (l[n] < '0' || l[n] > '9') return 0; que = que * 10 + l[n] - '0'; }
        if (l[12] && l[12] != ' ') return 0;
        h->dice = que;
        while ((n = linea(h, l, sizeof l, &quedan)) > 0) {
            if ((v = cabecera(l, "content-length:"))) {
                if (*v < '0' || *v > '9') return 0;
                for (x = 0; *v >= '0' && *v <= '9'; v++) if ((x = x * 10 + *v - '0') > 0x7FFFFFFF) return 0;
                while (*v == ' ') v++;
                if (*v || (largo >= 0 && largo != x)) return 0;
                largo = x;
            } else if ((v = cabecera(l, "transfer-encoding:"))) {
                if (trozos || !cabecera(v, "chunked") || v[7]) return 0;
                trozos = true;
            } else if ((v = cabecera(l, "content-encoding:"))) {
                if (!cabecera(v, "identity") || v[8]) return 0;
            } else if ((v = cabecera(l, "location:"))) {
                if (strlen(v) >= cabe) return 0;
                strcpy(otra, v);
            } else if ((v = cabecera(l, "date:"))) dia = fecha(v);
            else if ((v = cabecera(l, "retry-after:"))) {
                vuelve = fecha(v);
                for (x = 0; *v >= '0' && *v <= '9'; v++) if (x <= UN_DIA) x = x * 10 + *v - '0';
                while (*v == ' ') v++;
                h->d->espera = *v ? 0 : x > UN_DIA ? UN_DIA : (uint32_t)x;
            }
        }
        if (n < 0) return 0;
        // Si da una fecha, se cuenta desde la suya: la de aquí puede estar mal.
        if (dia && vuelve > dia) h->d->espera = vuelve - dia > UN_DIA ? UN_DIA : vuelve - dia;
        if (que >= 100 && que < 200) continue;           // un aviso: la de verdad viene detrás
        if (que != 200) return que;
        if (trozos) {
            if (largo >= 0) return 0;
            for (;;) {
                uint32_t mide = 0;
                quedan = 1024;
                if (linea(h, l, sizeof l, &quedan) < 1) return 0;
                for (n = 0; l[n] && l[n] != ';' && l[n] != ' '; n++) {
                    char c = l[n];
                    int k = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                    if (k < 0 || n > 6) return 0;
                    mide = mide << 4 | (uint32_t)k;
                }
                if (!n) return 0;
                if (!mide) return que;
                if (!cuerpo(h, mide) || linea(h, l, sizeof l, &quedan) != 0) return 0;
            }
        }
        if (largo >= 0) return (uint64_t)largo <= h->d->tope && cuerpo(h, (size_t)largo) ? que : 0;
        // Sin decir lo que ocupa: hasta que cuelgue, pero cifrado y despidiéndose. Si no, podría estar cortada.
        if (!h->c) return 0;
        for (;;) {
            if (h->va < h->hay && !guarda(h->d, h->b + h->va, (size_t)(h->hay - h->va))) return 0;
            h->va = 0;
            h->hay = lee(h, h->b, sizeof h->b);
            if (h->hay < 0) { h->hay = 0; return 0; }
            if (h->hay == 0) return que;
        }
    }
}

int descarga(Enlace *e, const char *url, Descarga *d) {
    char donde[2600], otra[2400];
    Direccion a;
    Hilo *h;
    int vez, que = 0, r = 3;
    uint32_t llevaba = 0;
    d->motivo[0] = 0;
    d->espera = 0;
    if (strlen(url) >= sizeof donde || (d->llave && !llave_vale(d->llave)) || (d->cuerpo && strlen(d->cuerpo) > 16384)) return falla(d, "Esa dirección no vale", NULL, NULL);
    strcpy(donde, url);
    if (!(h = pide_memoria(sizeof *h))) return falla(d, "No queda memoria", NULL, NULL);
    // Como mucho, tres veces a otro sitio.
    for (vez = 0; vez < 4; vez++) {
        if (!lee_direccion(donde, d->sin_cifrar, &a)) { falla(d, "Esa dirección no vale", NULL, NULL); break; }
        if (!abre_red(e, d) || (a.cifrada && !abre_cifrado(e, d))) break;
        memset(h, 0, sizeof *h);
        h->e = e; h->d = d; h->s = -1; h->visto = segundos(); h->lleva = llevaba;
        descarga_suelta(d);
        if (conecta(h, &a) && (!a.cifrada || cifra(h, &a))) {
            que = pide(h, &a) ? respuesta(h, otra, sizeof otra) : 0;
            if (!que && (h->dice == 429 || h->dice == 503)) que = h->dice;   // aunque lo demás no valga, pide calma
            if (que == 200) r = 1;
            else if (que == 404) r = 2;
            else if (que == 401) { r = 4; falla(d, "La cuenta ya no reconoce a este Chipnotik", NULL, NULL); }
            else if (que == 429 || que == 503) { r = 6; falla(d, a.maquina, " pide que se vuelva más tarde", NULL); }
            else if (que >= 400 && que < 500) { r = 5; falla(d, a.maquina, " dice que no", NULL); }
            else if (!que) falla(d, d->n >= d->tope ? "Manda más de lo que debe: " : "Se ha cortado o no se entiende: ", a.maquina, NULL);
            else falla(d, a.maquina, " ahora no puede atender", NULL);
        } else que = 0;
        cuelga(h);
        llevaba = lleva(h);
        if ((que != 301 && que != 302 && que != 303 && que != 307 && que != 308) || d->llave || d->cuerpo) break;
        d->motivo[0] = 0;
        if (otra[0] == '/' && otra[1] != '/') {
            // En la misma máquina. `a.camino` apunta dentro de `donde`: lo de delante se queda.
            size_t n = (size_t)(a.camino - donde);
            if (n + strlen(otra) >= sizeof donde) { falla(d, "Esa dirección no vale", NULL, NULL); break; }
            strcpy(donde + n, otra);
        } else strcpy(donde, otra);
        if (vez == 3) falla(d, a.maquina, " me manda de un sitio a otro", NULL);
    }
    suelta_memoria(h);
    if (r != 1) descarga_suelta(d);
    return r;
}

#endif
