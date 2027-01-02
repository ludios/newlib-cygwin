/* Files on a real file system whose names contain characters that Windows
   doesn't allow, seen through /proc/sys.  */
#include "nt.h"
#include <sys/cygwin.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char here[1000], path[1200], p[1300];
  mkdir ("sp.dir", 0700);
  close (open ("sp.dir/a*b", O_CREAT | O_WRONLY, 0600));
  close (open ("sp.dir/normal", O_CREAT | O_WRONLY, 0600));
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "sp.dir", here, sizeof here);
  for (char *c = here; *c; c++)
    if (*c == '\\')
      *c = '/';
  sprintf (path, "/proc/sys/GLOBAL??/%s", here);

  DIR *d = opendir (path);
  struct dirent *e;
  while ((e = readdir (d)))
    {
      struct stat st;
      if (*e->d_name == '.')
	continue;
      sprintf (p, "%s/%s", path, e->d_name);
      if (lstat (p, &st))
	printf ("BUG: in %s, readdir() returns \"%s\", but lstat() on it fails with %s, expected: works\n", path, e->d_name, strerror (errno));
      else
	printf ("ok: lstat() on \"%s\" works\n", e->d_name);
    }
}
