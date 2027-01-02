/* Nested symlinks with ".." in their targets: path_conv() checks that enough buffers are left, but for too few. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
int main (int argc, char **argv)
{
  char a[100], b[100]; int i, n, st, bad = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("nest", 0755); chdir ("nest"); mkdir ("dir", 0755);
  for (i = 1; i < 30; i++) { sprintf (a, "l%d", i); sprintf (b, "l%d/../dir", i + 1); unlink (a); symlink (b, a); }
  for (n = 1; n < 30; n++)
    {
      sprintf (a, "l%d", n); sprintf (b, "l%d/../dir", n + 1);
      unlink (a);
      if (argc > 1) { setenv ("LINK", a, 1); system ("CYGWIN=winsymlinks:sys ln -s C:/Windows $LINK"); } else symlink ("dir", a);
      if (!fork ()) { struct stat s; errno = 0; int r = stat ("l1", &s); if (r) printf ("   %d links: %d, %s\n", n, r, strerror (errno)); _exit (r ? 2 : 0); }
      wait (&st); if (st && st != 0x200) bad = 1, printf ("BUG: with %d symlinks, stat() ends the process with status 0x%x\n", n, st);
      unlink (a); symlink (b, a);
    }
  if (!bad) puts ("ok");
  return 0;
}
