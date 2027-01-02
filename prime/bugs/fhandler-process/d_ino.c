/* d_ino of readdir() must be st_ino of lstat(). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <sys/stat.h>

int
main ()
{
  const char *dirs[] = { "/proc/self", "/proc/self/fd", "/proc", "/tmp", NULL };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; dirs[i]; i++)
    {
      DIR *d = opendir (dirs[i]);
      struct dirent *e;
      struct stat st;
      int n = 0, bad = 0;
      while ((e = readdir (d)))
	{
	  char p[500];
	  sprintf (p, "%s/%s", dirs[i], e->d_name);
	  if (e->d_name[0] == '.' || lstat (p, &st))
	    continue;
	  n++;
	  if (st.st_ino != e->d_ino)
	    bad++;
	}
      printf ("%s: %d of %d entries of %s have a d_ino that isn't their st_ino, expected 0\n", bad ? "BUG" : "ok", bad, n, dirs[i]);
    }
}
