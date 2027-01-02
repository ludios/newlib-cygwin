/* dlopen ("./NAME") loads a library from a completely different directory if
   ./NAME doesn't exist. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "/tmp/slashXXXXXX";
  mkdtemp (dir); chdir (dir);
  void *h = dlopen ("./" LIB, RTLD_LAZY);
  Dl_info d = { 0 };
  if (h) dladdr (dlsym (h, "zlibVersion"), &d);
  printf ("%s: dlopen (\"./" LIB "\") in an empty directory returned %p (%s), expected NULL\n", h ? "BUG" : "ok", h, h ? d.dli_fname : dlerror ());
  chdir ("/"); rmdir (dir);
}
