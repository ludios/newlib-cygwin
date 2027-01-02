/* lseek () on a directory fails without setting errno. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/dev/disk/by-id", O_RDONLY);
  errno = 0;
  long r = lseek (fd, 0, SEEK_SET);
  if (r)
    printf ("BUG: lseek (fd, 0, SEEK_SET) = %ld, errno %d, expected 0\n", r,
	    errno);
  else
    printf ("ok\n");
  return 0;
}
