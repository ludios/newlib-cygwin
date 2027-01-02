/* write() of 2 GB in text mode.  The data is MAP_NORESERVE memory that nobody
   has touched, so to have something readable, the first 1 MB is normal. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/wait.h>
#ifdef __CYGWIN__
#include <io.h>
#else
#define setmode(fd, mode) 0
#endif

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  pipe (p);
  setmode (p[1], O_TEXT);
  fcntl (p[1], F_SETFL, O_NONBLOCK);
  size_t len = 2UL << 30;
  char *m = mmap (NULL, len, PROT_READ | PROT_WRITE,
		  MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  memset (m, 'x', 1 << 20);
  errno = 0;
  long n = write (p[1], m, len);
  printf ("%s write () of 2 GB in text mode to a nonblocking pipe: %ld, %s; "
	  "expected what fits\n", n > 0 ? "ok" : "BUG", n, strerror (errno));
  return 0;
}
