/* dlopen() with RTLD_NOLOAD loads a library that isn't loaded yet. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  void *h = dlopen (LIB, RTLD_LAZY | RTLD_NOLOAD);
  printf ("%s: dlopen (\"" LIB "\", RTLD_LAZY | RTLD_NOLOAD) returned %p, expected NULL, because nobody has loaded it\n", h ? "BUG" : "ok", h);
}
