# Chipnotik para AmigaOS 4 y MorphOS — guía para agentes

El [Chipnotik](https://github.com/FreeMEM/chipnotik) de escritorio (Pacto) llevado a PowerPC. Hermano de [chipnotik-68k](https://github.com/FreeMEM/chipnotik-68k).

## Reglas

- En español: código, comentarios, documentos y commits. Cada fichero cuenta en su cabecera lo que hace.
- La música y los chips no se copian aquí: salen de Chipnotik, y un arreglo en ellos se hace allí. Aquí va solo lo de PowerPC: sonido, ventana, ficheros y empaquetado.
- Lo que le falte a [Pacto](https://github.com/FreeMEM/pacto) se añade a Pacto.
- Compiladores cruzados: las imágenes `docker.io/walkero/amigagccondocker:os4-gcc11` y `:mos-gcc11`.
- PowerPC es big-endian, y Chipnotik solo se ha probado en little-endian: lo primero es comparar el sonido, muestra a muestra, con el de Linux.
- Los ficheros que se abren no son de fiar: se comprueba todo índice y se prueba con copias estropeadas.
- Un compilado que no se ha ejecutado no está probado. Lo que solo se ha visto en un emulador se dice así.
