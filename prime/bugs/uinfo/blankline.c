/* getpwent() doesn't return what follows an empty line in /etc/passwd. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      if (!access ("/etc/passwd", F_OK)) { puts ("/etc/passwd exists"); return 1; }
      FILE *f = fopen ("/etc/passwd", "w");
      fputs ("one:*:5001:544::/:/bin/sh\n\ntwo:*:5002:544::/:/bin/sh\n", f);
      fclose (f);
      system ("cp /etc/nsswitch.conf /tmp/blankline.sav; echo 'db_enum: files' > /etc/nsswitch.conf");
      system ("/cygdrive/c/Windows/System32/cmd.exe /c blankline.exe 2");
      system ("cp /tmp/blankline.sav /etc/nsswitch.conf; rm /tmp/blankline.sav");
      unlink ("/etc/passwd");
      return 0;
    }
  char got[1000] = "";
  struct passwd *pw;
  while ((pw = getpwent ()))
    strcat (strcat (got, " "), pw->pw_name);
  printf ("%s getpwent() returned:%s, expected: one two\n", strcmp (got, " one two") ? "BUG" : "ok", got);
  return 0;
}
