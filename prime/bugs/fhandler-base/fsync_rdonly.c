/* fsync() of a descriptor that is only open for reading */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("fsync_rdonly.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0600);
  write (fd, "x", 1);
  close (fd);
  fd = open ("fsync_rdonly.tmp", O_RDONLY);
  errno = 0;
  int n = fsync (fd);
  printf ("%s fsync () of an O_RDONLY descriptor: %d, %s; expected 0\n",
	  n ? "BUG" : "ok", n, strerror (errno));
  unlink ("fsync_rdonly.tmp");
  return 0;
}
