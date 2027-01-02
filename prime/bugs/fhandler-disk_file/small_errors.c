/* fallocate() with an unsupported mode, posix_fadvise() with a negative length,
   and st_dev of a FIFO */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
int
main (void)
{
  struct stat st, dir;
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("se", O_CREAT | O_RDWR | O_TRUNC, 0600);
  ftruncate (fd, 1 << 20);
  errno = 0;
  int res = fallocate (fd, FALLOC_FL_COLLAPSE_RANGE, 0, 65536);
  printf ("%s: fallocate (FALLOC_FL_COLLAPSE_RANGE) = %d (%s); expected 0 or EOPNOTSUPP\n",
	  res && errno != EOPNOTSUPP ? "BUG" : "ok", res, strerror (errno));
  res = posix_fadvise (fd, 0, -1, POSIX_FADV_NORMAL);
  printf ("%s: posix_fadvise (fd, 0, -1, POSIX_FADV_NORMAL) = %d; expected EINVAL (22)\n",
	  res == EINVAL ? "ok" : "BUG", res);
  unlink ("se");
  unlink ("fifo");
  mkfifo ("fifo", 0600);
  lstat ("fifo", &st);
  lstat (".", &dir);
  unlink ("fifo");
  printf ("%s: st_dev of a FIFO is %lx, and of its directory %lx; expected the same\n",
	  st.st_dev == dir.st_dev ? "ok" : "BUG", (long) st.st_dev, (long) dir.st_dev);
  return 0;
}
