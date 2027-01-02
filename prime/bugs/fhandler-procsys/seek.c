/* rewinddir() and seekdir() below /proc/sys.  */
#include "nt.h"

static int dots, found;
static char event[100];

static int
count (DIR *d)
{
  int n = 0;
  struct dirent *e;
  dots = found = 0;
  while ((e = readdir (d)))
    {
      n++;
      if (!strcmp (e->d_name, ".") || !strcmp (e->d_name, ".."))
	dots++;
      if (!strcmp (e->d_name, event))
	found = 1;
    }
  return n;
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  wchar_t w[100];
  char dir[100];
  swprintf (w, 100, L"\\BaseNamedObjects\\procsys-%d", getpid ());
  sprintf (dir, "/proc/sys/BaseNamedObjects/procsys-%d", getpid ());
  HANDLE h = make ('d', NULL, w, NULL);
  make ('e', h, L"old", NULL);

  DIR *d = opendir (dir);
  int n = count (d), dots1 = dots;
  strcpy (event, "new");
  make ('e', h, L"new", NULL);
  rewinddir (d);
  int n2 = count (d);
  printf ("%s: readdir() finds %d entries, %d of them . and ..; after rewinddir(), it finds %d of . and .., expected 2\n",
	  dots != 2 ? "BUG" : "ok", n, dots1, dots);
  printf ("%s: after rewinddir(), readdir() %s a new object, expected: finds it\n", found ? "ok" : "BUG", found ? "finds" : "doesn't find");
  closedir (d);

  d = opendir (dir);
  count (d);
  seekdir (d, telldir (d));
  n = count (d);
  printf ("%s: after seekdir (d, telldir (d)) at the end, readdir() finds %d more entries, expected 0\n", n ? "BUG" : "ok", n);
}
