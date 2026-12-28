/* Para MorphOS: con la biblioteca de C de su gcc (-noixemul), un programa sin ningún destructor se queda colgado al salir, y con
   él la máquina. Uno que no hace nada lo evita. Va en un solo fichero de cada programa, con -include. */
static void __attribute__((destructor, used)) mos_fin(void) { __asm__ volatile (""); }
