/* dlsym() with a handle only looks in that one module, not in the libraries
   that it depends on. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  void *h = dlopen (NULL, RTLD_LAZY);
  void *f = dlsym (h, "printf");
  printf ("%s: dlsym (dlopen (NULL), \"printf\") returned %p, expected the address of printf()\n", f ? "ok" : "BUG", f);
#ifdef __CYGWIN__
  const char *name = "cygreadline7.dll", *sym = "tputs"; /* needs cygncursesw-10.dll, which has it */
#else
  const char *name = LIB, *sym = "printf";
#endif
  h = dlopen (name, RTLD_LAZY);
  if (!h) { printf ("dlopen %s: %s\n", name, dlerror ()); return 1; }
  f = dlsym (h, sym);
  printf ("%s: dlsym (dlopen (\"%s\"), \"%s\") returned %p, expected the function of its dependency\n", f ? "ok" : "BUG", name, sym, f);
}
