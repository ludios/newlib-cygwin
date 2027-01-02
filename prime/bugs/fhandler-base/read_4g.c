/* read() with a length of 4 GB: the buffer is MAP_NORESERVE memory of which
   only the first page is touched, and the file has only 10 bytes. */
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
  size_t len = 4UL << 30;
  char *m = mmap (NULL, len, PROT_READ | PROT_WRITE,
		  MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  m[0] = 'x';
  unlink ("read_4g.tmp");
  int fd = open ("read_4g.tmp", O_RDWR | O_CREAT, 0600);
  write (fd, "0123456789", 10);
  lseek (fd, 0, SEEK_SET);
  long n = read (fd, m, len);
  printf ("%s read () of 4 GB from a file of 10 bytes: %ld; expected 10\n",
	  n == 10 ? "ok" : "BUG", n);
  lseek (fd, 0, SEEK_SET);
  n = read (fd, m, len + 4);
  printf ("%s read () of 4 GB + 4 from a file of 10 bytes: %ld; expected 10\n",
	  n == 10 ? "ok" : "BUG", n);
  unlink ("read_4g.tmp");
  return 0;
}
