/* fallocate (FALLOC_FL_ZERO_RANGE) on an O_TMPFILE file */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open (".", O_TMPFILE | O_RDWR, 0600);
  write (fd, "data", 4);
  errno = 0;
  int res = fallocate (fd, FALLOC_FL_ZERO_RANGE, 0, 4);
  printf ("%s: fallocate (FALLOC_FL_ZERO_RANGE) on an O_TMPFILE file = %d (%s); expected 0\n",
	  res ? "BUG" : "ok", res, strerror (errno));
  return 0;
}
