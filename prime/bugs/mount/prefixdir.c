/* With a cygdrive prefix of two components, readdir("/") returns a slash. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>
#include <sys/mount.h>
int main (void)
{
  int bug = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  printf ("mount = %d\n", mount (NULL, "/mnt/drives", MOUNT_CYGDRIVE));
  DIR *d = opendir ("/");
  struct dirent *e;
  while ((e = readdir (d)))
    {
      printf (" %s", e->d_name);
      if (strchr (e->d_name, '/'))
        bug = 1;
    }
  closedir (d);
  printf ("\n%s names of / with a slash: %d, expected 0\n", bug ? "BUG" : "ok", bug);
  return 0;
}
