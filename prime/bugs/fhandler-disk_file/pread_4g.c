/* pread() and pwrite() with a length of 4 GB */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  size_t len = 1UL << 32;
  char *buf = mmap (NULL, len, PROT_READ | PROT_WRITE,
		    MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  int fd = open ("small", O_CREAT | O_RDWR | O_TRUNC, 0600);
  write (fd, "hello", 5);
  ssize_t res = pread (fd, buf, len, 0);
  unlink ("small");
  printf ("%s: pread() of 0x%lx bytes from a file with 5 bytes = %zd; expected 5\n",
	  res == 5 ? "ok" : "BUG", len, res);
  return 0;
}
