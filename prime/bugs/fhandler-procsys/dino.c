/* d_ino must be the same as st_ino.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *dirs[] = { "/proc/sys", "/proc/sys/Device", "/proc/sys/GLOBAL??", "/proc/sys/KnownDlls" };
  for (int i = 0; i < (argc > 1 ? argc - 1 : 4); i++)
    {
      if (argc > 1)
	dirs[i] = argv[i + 1];
      DIR *d = opendir (dirs[i]);
      struct dirent *e;
      int n = 0, diff = 0;
      char example[1000] = "";
      while ((e = readdir (d)))
	{
	  char path[1000];
	  struct stat st;
	  sprintf (path, "%s/%s", dirs[i], e->d_name);
	  if (lstat (path, &st))
	    continue;
	  n++;
	  if (st.st_ino != e->d_ino && !diff++)
	    sprintf (example, ", e.g. %s: d_ino %#llx, st_ino %#llx", e->d_name, (long long) e->d_ino, (long long) st.st_ino);
	}
      closedir (d);
      printf ("%s: in %s, %d of %d entries have a d_ino that isn't st_ino%s, expected 0\n", diff ? "BUG" : "ok", dirs[i], diff, n, example);
    }
}
