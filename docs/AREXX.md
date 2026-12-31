# Mandar a Chipnotik desde otro programa

Mientras está abierto, Chipnotik atiende en el puerto ARexx `CHIPNOTIK`. Las órdenes son las de
[Chipnotik para el Amiga de siempre](https://github.com/FreeMEM/chipnotik-68k), y quien mande a uno puede mandar al otro.

Solo hay una copia: si ya está abierto, `Chipnotik "Work:Musica/tema.mod"` le pasa la canción a la primera y se va; sin canción, le
hace ponerse delante. Así que para que suene algo vale con lanzar `Chipnotik "ruta de la canción"`, esté abierto o no.

## Órdenes

No importan las mayúsculas. El fichero puede ir entre comillas, y conviene que lleve la ruta entera.

| Orden | Qué hace | `RESULT` |
|---|---|---|
| `OPEN fichero` | Deja la cola con esa sola canción y la toca. Contesta cuando suena, o cuando sabe que no va a sonar | El título |
| `ADD fichero` | La añade al final de la cola; si no sonaba nada, la toca | Cuántas hay, o el título si se pone a sonar |
| `PLAY` | Sigue tras `PAUSE`; si no sonaba nada, toca la elegida en la ventana | |
| `PAUSE` | Calla, sin perder el sitio | |
| `STOP` | Calla y vuelve al principio | |
| `NEXT`, `PREV` | La siguiente o la anterior | El título |
| `GETSTATE` | | `PLAYING`, `PAUSED` o `STOPPED` |
| `GETTITLE` | | El título de lo que suena, que puede estar vacío |
| `GETFILE` | | Su fichero |
| `GETPOS` | | Cinco números: canción, cuántas hay, segundo, cuántos segundos dura (0, no se sabe) y 0 |
| `GETERROR` | | Por qué falló la última orden que falló |
| `VERSION` | | `Chipnotik` y su versión |
| `SHOW` | Pone la ventana delante | |
| `HIDE` | Aquí no hay dónde esconderla: RC 5 | |
| `QUIT` | Acaba el programa | |

`RC` es 0 si fue bien, 5 si no había nada que hacer (`NEXT` en la última, `PAUSE` parado) y 10 si no se pudo.

Al acabar la última canción de la cola se vuelve a la primera, como en la ventana.

## En qué se diferencia del de 68k

- `OPEN` y `ADD` quieren un fichero: un cajón da 10. En la ventana, soltar un cajón cambia la carpeta de la música, y eso no se deja
  a otro programa.
- El fichero se copia en la carpeta de la música, en "añadidas", si no está ya en ella: el programa solo lee de ahí. Hasta 64 MB.
- `GETPOS` da segundos, y no posiciones: muchos formatos no las tienen.

## Sin ARexx

El puerto está aunque no esté en marcha ARexx, ni `rexxsyslib.library` instalada. Otro programa puede mandarle un `RexxMsg` hecho a
mano, con `REXX` de nombre, y tendrá el `RC`; `RESULT` no, porque ese texto lo hace la biblioteca. `lanzador.c` lo hace así.

## Ejemplo

```rexx
/* Toca una canción y dice cuál es */
options results
address CHIPNOTIK
'OPEN "Work:Musica/una cancion.mod"'
if rc = 0 then say 'Suena' result
else do
    'GETERROR'
    say result
end
```

## Lo que no se cree

El puerto no se fía de lo que llega. Una orden de más de 1100 letras, o con caracteres que no son texto, se rechaza. Los ficheros solo se
abren para leerlos, y pasan las mismas comprobaciones que cualquiera. Si la ruta es de un disco que no está, falla, en vez de pedirlo
en pantalla.
