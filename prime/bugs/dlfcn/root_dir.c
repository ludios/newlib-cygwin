/* dlopen ("/libNAME.so") doesn't look for /cygNAME.dll. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  system ("cp /bin/cygz.dll /cygrootdir.dll; cp /bin/cygz.dll /tmp/cygrootdir.dll");
  void *h1 = dlopen ("/tmp/librootdir.so", RTLD_LAZY), *h2 = dlopen ("/librootdir.so", RTLD_LAZY);
  printf ("%s: dlopen() found /tmp/cygrootdir.dll for /tmp/librootdir.so: %p, and /cygrootdir.dll for /librootdir.so: %p\n", h1 && !h2 ? "BUG" : "ok", h1, h2);
  system ("rm -f /cygrootdir.dll /tmp/cygrootdir.dll");
}
