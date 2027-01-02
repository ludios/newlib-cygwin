/* lseek (fd, 0, SEEK_SET) after posix_getdents() in the root of a drive */
#define _POSIX_C_SOURCE 202405L
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
static int
count_dots (int fd)
{
  char buf[40000];
  ssize_t len;
  int dots = 0;
  while ((len = posix_getdents (fd, buf, sizeof buf, 0)) > 0)
    for (struct posix_dent *d = (void *) buf; (char *) d < buf + len;
	 d = (void *) ((char *) d + d->d_reclen))
      if (!strcmp (d->d_name, ".") || !strcmp (d->d_name, ".."))
	dots++;
  return dots;
}
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/cygdrive/c", O_RDONLY);
  int first = count_dots (fd);
  lseek (fd, 0, SEEK_SET);
  int second = count_dots (fd);
  printf ("%s: posix_getdents() returned %d of '.' and '..', and after lseek (fd, 0, SEEK_SET) %d; expected the same\n",
	  first == second ? "ok" : "BUG", first, second);
  return 0;
}
