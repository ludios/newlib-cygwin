/* After rewinddir(), readdir() must return the same entries again. */
#include <stdio.h>
#include <string.h>
#include <dirent.h>

static int
count (DIR *d, int *dots)
{
  int n = 0;
  struct dirent *e;
  *dots = 0;
  for (; (e = readdir (d)); n++)
    *dots += !strcmp (e->d_name, ".") || !strcmp (e->d_name, "..");
  return n;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *const dirs[] = { "/", "/proc", "/proc/sys", "/proc/sysvipc", NULL };
  for (int i = 0; dirs[i]; i++)
    {
      DIR *d = opendir (dirs[i]);
      if (!d)
	continue;
      int dots, dots2, n = count (d, &dots);
      rewinddir (d);
      int n2 = count (d, &dots2);
      printf ("%s: %s: %d entries with %d of . and .., after rewinddir() %d with %d\n", dots2 == 2 ? "ok" : "BUG", dirs[i], n, dots, n2, dots2);
      closedir (d);
    }
  return 0;
}
