/* getusershell() returns the words of comments in /etc/shells. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
#ifdef __CYGWIN__
  rename ("/etc/shells", "/etc/shells.old");
  FILE *f = fopen ("/etc/shells", "w");
  fputs ("# Shells that users may have:\n/bin/sh\n# /bin/zsh\n", f);
  fclose (f);
  char *s; int bad = 0;
  printf ("getusershell() returned");
  while ((s = getusershell ())) { printf (" \"%s\"", s); bad += !!strcmp (s, "/bin/sh"); }
  printf ("\n%s: %d words of comments returned, among them /bin/zsh, expected only /bin/sh\n", bad ? "BUG" : "ok", bad);
  unlink ("/etc/shells");
  rename ("/etc/shells.old", "/etc/shells");
#endif
  return 0;
}
