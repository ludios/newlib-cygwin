/* After rewinddir(), readdir() must see new descriptors in /proc/self/fd. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>

static int
find (DIR *d, int fd)
{
  struct dirent *e;
  int found = 0;
  while ((e = readdir (d)))
    if (e->d_name[0] != '.' && atoi (e->d_name) == fd)
      found = 1;
  return found;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DIR *d = opendir ("/proc/self/fd");
  find (d, 0);
  int fd = open ("/dev/null", O_RDONLY);
  rewinddir (d);
  int a = find (d, fd);
  int b = find (opendir ("/proc/self/fd"), fd);
  printf ("%s: new descriptor %d found after rewinddir(): %d, after a new opendir(): %d, expected 1, 1\n",
	  a && b ? "ok" : "BUG", fd, a, b);
}
