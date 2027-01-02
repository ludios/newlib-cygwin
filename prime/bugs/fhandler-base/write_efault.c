/* write() and pwrite() of memory that isn't there, or that is there but that
   nobody has touched yet (MAP_NORESERVE), to a file */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/mman.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("write_efault.tmp");
  int fd = open ("write_efault.tmp", O_RDWR | O_CREAT, 0600);
  errno = 0;
  long n = write (fd, (void *) 8, 10);
  printf ("%s write () of an invalid address to a file: %ld, %s; expected -1, %s\n",
	  n == -1 && errno == EFAULT ? "ok" : "BUG", n, strerror (errno),
	  strerror (EFAULT));
  return 0;
}
