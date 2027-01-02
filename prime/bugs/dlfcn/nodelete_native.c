/* RTLD_NODELETE of a Windows DLL is forgotten after fork(): dlclose() in the
   child unloads the DLL. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  void *h = dlopen ("/cygdrive/c/Windows/System32/version.dll", RTLD_LAZY | RTLD_NODELETE);
  void *f = dlsym (h, "GetFileVersionInfoSizeA");
  if (!f) { printf ("dlopen: %s\n", dlerror ()); return 1; }
  if (fork () == 0)
    {
      int r = dlclose (h);
      Dl_info d;
      int loaded = dladdr (f, &d);
      printf ("%s: in the child, after dlclose() = %d, version.dll is %s, expected loaded\n", loaded ? "ok" : "BUG", r, loaded ? "loaded" : "unloaded");
      _exit (0);
    }
  wait (NULL);
  /* In the parent, the second dlclose() is one too many, so only look at the DLL. */
  Dl_info d;
  dlclose (h);
  printf ("%s: in the parent, after dlclose(), version.dll is %s\n", dladdr (f, &d) ? "ok" : "BUG", dladdr (f, &d) ? "loaded" : "unloaded");
}
