/* cars_libc.c -- small libc shims for libCars.so */
#include <stddef.h>
int b_fputc(int c, void *fp);
int b_umask(int mask) { (void)mask; return 022; }
int b___swbuf(int c, void *fp) { return b_fputc(c, fp); }
