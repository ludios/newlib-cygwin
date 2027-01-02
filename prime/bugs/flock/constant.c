/* fcntl (F_SETLK) only reads the struct flock.  */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const struct flock constant = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_len = 1 };

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct flock variable = constant;
  int fd = open ("constant.lock", O_RDWR | O_CREAT, 0600);
  int res = fcntl (fd, F_SETLK, &constant);
  printf ("%s fcntl (F_SETLK) with a static const struct flock: %d (%s), expected 0\n",
	  res ? "BUG" : "ok ", res, res ? strerror (errno) : "no error");
  res = fcntl (fd, F_SETLK, &variable);
  printf ("%s l_type was F_WRLCK (%d) before fcntl (F_SETLK), and is %d after it, expected the same\n",
	  variable.l_type == F_WRLCK ? "ok " : "BUG", F_WRLCK, variable.l_type);
  variable.l_type = 0x77;
  res = fcntl (fd, F_SETLK, &variable);
  printf ("%s l_type 0x77: %d (%s), expected -1, EINVAL\n",
	  res == -1 && errno == EINVAL ? "ok " : "BUG", res, res ? strerror (errno) : "no error");
  unlink ("constant.lock");
}
