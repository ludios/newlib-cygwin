#include <errno.h>
#include <locale.h>
#include <math.h>
#include <monetary.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
/* Prints one line: BUG if GOT isn't EXPECTED, otherwise ok. Shows bytes of
   incomplete or unusual characters as <xx>. */
static void quote (const char *s)
{
  putchar ('"');
  for (; *s; s++)
    if ((unsigned char) *s >= 0x80) printf ("<%02x>", (unsigned char) *s); else putchar (*s);
  putchar ('"');
}
static void check (const char *what, const char *got, const char *expected)
{
  printf ("%s %s writes ", strcmp (got, expected) ? "BUG" : "ok", what);
  quote (got); printf (", expected "); quote (expected); puts ("");
}
static void set (const char *name)
{
  if (!setlocale (LC_ALL, name)) { printf ("no locale %s\n", name); exit (1); }
}
