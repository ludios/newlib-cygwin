/* fcntl (F_SETFL) can't switch off O_DIRECT, but claims that it has.  dd does
   this before it writes the last, shorter block with oflag=direct. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("setfl_direct.tmp", O_RDWR | O_CREAT | O_TRUNC | O_DIRECT, 0600);
  int n = fcntl (fd, F_SETFL, fcntl (fd, F_GETFL) & ~O_DIRECT);
  printf ("%s F_SETFL without O_DIRECT: %d, and O_DIRECT is then %s; expected 0 "
	  "and off\n", fcntl (fd, F_GETFL) & O_DIRECT ? "BUG" : "ok", n,
	  fcntl (fd, F_GETFL) & O_DIRECT ? "on" : "off");
  errno = 0;
  n = write (fd, "0123456789", 10);
  printf ("%s write () of 10 bytes after that: %d, %s; expected 10\n",
	  n == 10 ? "ok" : "BUG", n, strerror (errno));
  unlink ("setfl_direct.tmp");
  return 0;
}
