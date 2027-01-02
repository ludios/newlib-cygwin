/* write() and pwrite() of MAP_NORESERVE memory that nobody has touched yet.
   read() into such memory works. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/mman.h>

static void
check (const char *what, long n)
{
  printf ("%s %s of untouched MAP_NORESERVE memory: %ld, %s; expected 10\n",
	  n == 10 ? "ok" : "BUG", what, n, strerror (errno));
  errno = 0;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("write_noreserve.tmp");
  int fd = open ("write_noreserve.tmp", O_RDWR | O_CREAT, 0600), p[2];
  pipe (p);
  char *m = mmap (NULL, 1 << 20, PROT_READ | PROT_WRITE,
		  MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  errno = 0;
  check ("write () to a file", write (fd, m, 10));
  check ("write () to a pipe", write (p[1], m + 65536, 10));
  check ("pwrite () to a file", pwrite (fd, m + 2 * 65536, 10, 0));
  lseek (fd, 0, SEEK_SET);
  pwrite (fd, "0123456789", 10, 0);
  check ("read () into a page", read (fd, m + 3 * 65536, 10));
  m[4 * 65536];
  check ("write () of a page that was read before", write (fd, (*(volatile char *) &m[4 * 65536], m + 4 * 65536), 10));
  unlink ("write_noreserve.tmp");
  return 0;
}
