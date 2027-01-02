/* cuserid() writes the whole user name into a buffer of L_cuserid (9) bytes.
   The program lets /etc/passwd call the user "administrator" and starts itself
   again through cmd.exe, because that file is only read by a new process tree. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pwd.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      struct passwd *pw = getpwuid (getuid ());
      if (access ("/etc/passwd", F_OK) == 0) { printf ("/etc/passwd exists\n"); return 1; }
      FILE *f = fopen ("/etc/passwd", "w");
      fprintf (f, "administrator:*:%u:%u:%s:%s:%s\n", pw->pw_uid, pw->pw_gid, pw->pw_gecos, pw->pw_dir, pw->pw_shell);
      fclose (f);
      system ("/cygdrive/c/Windows/System32/cmd.exe /c cuserid.exe 2");
      unlink ("/etc/passwd");
      return 0;
    }
  struct { char buf[L_cuserid]; char next[23]; } s;
  memset (&s, '#', sizeof s);
  cuserid (s.buf);
  if (s.next[0] != '#')
    printf ("BUG cuserid (char[L_cuserid = %d]) wrote %d bytes, \"%s\", expected at most %d, \"administ\"\n", L_cuserid, (int) strlen (s.buf) + 1, s.buf, L_cuserid);
  else
    printf ("ok \"%.9s\"\n", s.buf);
  return 0;
}
