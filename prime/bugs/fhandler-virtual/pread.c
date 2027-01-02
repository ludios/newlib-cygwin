/* pread() on a file of /proc */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char b[20];
  int fd = open ("/proc/version", O_RDONLY);
  errno = 0;
  ssize_t n = pread (fd, b, 10, 0);
  printf ("%s: pread (fd, b, 10, 0) on /proc/version returned %zd (%s), expected 10\n", n == 10 ? "ok" : "BUG", n, strerror (errno));
  return 0;
}
