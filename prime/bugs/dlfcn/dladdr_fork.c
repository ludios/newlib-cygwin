/* After a fork() that used the hardlinks in /var/run/cygfork, dladdr() in the
   child returns the path of the hardlink. Needs /var/run/cygfork, made before
   the first Cygwin process started. */
#include "lib.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  system ("rm -rf plug; mkdir plug; cp /bin/cygz.dll plug/foo.dll");
  void *f = dlsym (dlopen ("/test/plug/foo.dll", RTLD_LAZY), "zlibVersion");
  /* As if the package had been updated. */
  rename ("plug/foo.dll", "plug/foo.dll.old");
  Dl_info d;
  dladdr (f, &d); printf ("parent: %s\n", d.dli_fname);
  pid_t p = fork ();
  if (p == 0)
    {
      dladdr (f, &d);
      printf ("%s: in the child, dladdr() returned %s, expected /test/plug/foo.dll\n", strcmp (d.dli_fname, "/test/plug/foo.dll") ? "BUG" : "ok", d.dli_fname);
      _exit (0);
    }
  if (p < 0) printf ("fork: %s\n", strerror (errno));
  wait (NULL);
}
