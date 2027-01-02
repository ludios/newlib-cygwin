/* Lines of /etc/passwd that are commented out are still used, if the user is
   looked up by uid or SID. fgetpwent() of Linux skips them. */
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
      struct passwd *pw = getpwuid (getuid ());
      if (!access ("/etc/passwd", F_OK)) { puts ("/etc/passwd exists"); return 1; }
      FILE *f = fopen ("/etc/passwd", "w");
      fprintf (f, "#old:*:5001:%u:%s:/home/old:/bin/tcsh\n", pw->pw_gid, pw->pw_gecos);
      fclose (f);
      system ("/cygdrive/c/Windows/System32/cmd.exe /c comment.exe 2");
      unlink ("/etc/passwd");
      return 0;
    }
  struct passwd *pw = getpwuid (getuid ());
  if (pw->pw_name[0] == '#')
    printf ("BUG the user of this process is \"%s\", uid %u, home %s, from a commented line of /etc/passwd\n", pw->pw_name, pw->pw_uid, pw->pw_dir);
  else
    printf ("ok \"%s\"\n", pw->pw_name);
  return 0;
}
