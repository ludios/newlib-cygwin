/* After /etc/passwd was missing during two lookups, a new one is never read. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pwd.h>
static void put (const char *s)
{
  FILE *f = fopen ("/etc/passwd", "w");
  fputs (s, f);
  fclose (f);
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      if (!access ("/etc/passwd", F_OK)) { puts ("/etc/passwd exists"); return 1; }
      put ("one:*:5001:544::/:/bin/sh\n");
      system ("/cygdrive/c/Windows/System32/cmd.exe /c recreate.exe 2");
      unlink ("/etc/passwd");
      return 0;
    }
  for (int n = 1; n <= 2; n++)
    {
      char name[20];
      unlink ("/etc/passwd");
      for (int i = 0; i < n; i++)
	getpwnam (i ? "nobody1" : "nobody2");
      sprintf (name, "new%d", n);
      char line[100];
      sprintf (line, "%s:*:%d:544::/:/bin/sh\n", name, 5001 + n);
      put (line);
      struct passwd *pw = getpwnam (name);
      printf ("%s getpwnam() of a user in the new /etc/passwd, after %d lookups without the file: %s\n", pw ? "ok" : "BUG", n, pw ? pw->pw_name : "NULL, expected an entry");
    }
  return 0;
}
