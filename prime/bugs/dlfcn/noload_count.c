/* dlclose() fails for a handle from dlopen() with RTLD_NOLOAD, and the library
   stays loaded forever. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  void *h1 = dlopen (LIB, RTLD_LAZY), *h2 = dlopen (LIB, RTLD_LAZY | RTLD_NOLOAD);
  void *f = dlsym (h1, "zlibVersion");
  int r1 = dlclose (h1), r2 = dlclose (h2);
  Dl_info d;
  printf ("%s: dlclose() of the handle from RTLD_NOLOAD returned %d (%s), expected 0\n", r2 ? "BUG" : "ok", r2, r2 ? dlerror () : "-");
  int loaded = dladdr (f, &d);
  printf ("%s: the library is%s loaded after the last dlclose()\n", loaded ? "BUG" : "ok", loaded ? " still" : "n't");
}
