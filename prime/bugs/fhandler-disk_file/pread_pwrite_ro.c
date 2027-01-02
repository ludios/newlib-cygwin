/* pwrite() after pread() on a file that was created without write permission */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
int
main (void)
{
  char c;
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("ro");
  int fd = open ("ro", O_CREAT | O_EXCL | O_RDWR, 0444);
  ssize_t r1 = pwrite (fd, "abc", 3, 0);
  ssize_t r2 = pread (fd, &c, 1, 0);
  errno = 0;
  ssize_t r3 = pwrite (fd, "xyz", 3, 0);
  unlink ("ro");
  printf ("%s: pwrite() = %zd, pread() = %zd, the next pwrite() = %zd (%s); expected 3, 1 and 3\n",
	  r1 == 3 && r2 == 1 && r3 == 3 ? "ok" : "BUG", r1, r2, r3, strerror (errno));
  return 0;
}
