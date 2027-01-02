/* lseek (fd, 0, SEEK_SET) on the directory /proc/self. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/proc/self", O_RDONLY | O_DIRECTORY);
  errno = 0;
  long r = lseek (fd, 0, SEEK_SET);
  printf ("%s: lseek = %ld, errno = %d, expected 0, 0\n", r ? "BUG" : "ok", r, errno);
}
