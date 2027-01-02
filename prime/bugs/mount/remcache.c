/* fs_info_cache takes a local volume for a remote one, if the process has used a
   share of the same volume before (and vice versa), because only the volume's
   label, serial number and creation time are in the hash. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <mntent.h>
#include <sys/stat.h>
static const char *type (const char *dir)
{
  static char t[80];
  struct mntent *m;
  FILE *f = setmntent (MOUNTED, "r");
  strcpy (t, "?");
  while ((m = getmntent (f)))
    if (!strcmp (m->mnt_dir, dir))
      strcpy (t, m->mnt_type);
  endmntent (f);
  return t;
}
int main (int argc, char **argv)
{
  struct stat st;
  int r;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1) /* fresh process */
    {
      r = stat (argv[1], &st);
      printf ("%s another process: stat (\"%s\") = %d, expected 0\n", r ? "BUG" : "ok", argv[1], r);
      printf ("type of / is %s\n", type ("/"));
      return 0;
    }
  errno = 0;
  r = stat ("//localhost/c$/Windows", &st);
  printf ("stat (//localhost/c$/Windows) = %d\n", r);
  printf ("type of / is %s\n", type ("/"));
  close (open ("/test/name.", O_CREAT | O_RDWR, 0644));
  printf ("stat (\"/test/name.\") = %d\n", stat ("/test/name.", &st));
  fflush (stdout);
  if (!fork ())
    execl (argv[0], argv[0], "/test/name.", NULL);
  wait (0);
  system ("ls -l /test | grep name | cat -v; cmd=/cygdrive/c/Windows/System32/cmd.exe; $cmd /c dir /b /x 'C:\\b\\mount\\test\\name*'");
  unlink ("/test/name.");
  return 0;
}
