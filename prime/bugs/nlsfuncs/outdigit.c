/* The digits of a locale are garbage if its charset doesn't have them. */
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void show (const char *s)
{
  for (printf (" \""); *s; s++)
    printf (*s > ' ' && *s < 127 ? "%c" : "\\x%02x", (unsigned char) *s);
  printf ("\"");
}

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "ar_SA");	/* ISO-8859-6, as on Linux */
  const char *one = nl_langinfo (_NL_CTYPE_OUTDIGIT1_MB), *nine = nl_langinfo (_NL_CTYPE_OUTDIGIT9_MB);
  /* The string of the 9 is in a freed block, which somebody else gets now. */
  for (int i = 0; i < 100; i++)
    memset (malloc (256), 'x', 255);
  int bad = strcmp (one, "1") || strcmp (nine, "9");
  printf ("%s digits 1 and 9 of ar_SA are", bad ? "BUG" : "ok");
  show (one);
  show (nine);
  printf (", expected \"1\" \"9\", as with glibc\n");
}
