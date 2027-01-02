/* pwrite() with a negative offset */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#ifndef O_TEXT
#define O_TEXT 0
#endif
int
main (void)
{
  char buf[32] = { 0 };
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("neg", O_CREAT | O_RDWR | O_TRUNC, 0600);
  write (fd, "0123456789", 10);
  lseek (fd, 3, SEEK_SET);
  errno = 0;
  ssize_t r1 = pwrite (fd, "XX", 2, -1);
  int e1 = errno;
  pread (fd, buf, 31, 0);
  close (fd);
  fd = open ("neg", O_CREAT | O_RDWR | O_TRUNC | O_TEXT, 0600);
  write (fd, "0123456789", 10);
  lseek (fd, 3, SEEK_SET);
  ssize_t r2 = pwrite (fd, "XX", 2, -1);
  close (fd);
  unlink ("neg");
  printf ("%s: pwrite (fd, \"XX\", 2, -1) = %zd (errno %d), and the file contains '%s'; with O_TEXT, it is %zd; expected -1 with EINVAL (22), and '0123456789'\n",
	  r1 == -1 && r2 == -1 ? "ok" : "BUG", r1, e1, buf, r2);
  return 0;
}
