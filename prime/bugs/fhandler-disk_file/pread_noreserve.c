/* pread() into new MAP_NORESERVE memory, after another one ended at the end
   of the file */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/mman.h>
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("nr", O_CREAT | O_RDWR | O_TRUNC, 0600);
  write (fd, "hello", 5);
  char *buf = mmap (NULL, 1 << 20, PROT_READ | PROT_WRITE,
		    MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  ssize_t r1 = pread (fd, buf, 5, 0);
  ssize_t r2 = pread (fd, buf + (1 << 19), 5, 0);
  char *ro = mmap (NULL, 65536, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  errno = 0;
  ssize_t r3 = pread (fd, ro, 5, 0);
  unlink ("nr");
  printf ("%s: the first pread() = %zd, the second one into new MAP_NORESERVE memory = %zd, one into read-only memory = %zd (errno %d); expected 5, 5 and -1 (errno 14)\n",
	  r1 == 5 && r2 == 5 && r3 == -1 ? "ok" : "BUG", r1, r2, r3, errno);
  return 0;
}
