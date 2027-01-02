/* fcntl (F_SETLK) changes the struct flock of the program */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

static const struct flock whole_file = { .l_type = F_WRLCK, .l_whence = SEEK_SET };

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("setlk_const.tmp", O_RDWR | O_CREAT, 0600);
  errno = 0;
  int n = fcntl (fd, F_SETLK, &whole_file);
  printf ("%s F_SETLK with a const struct flock: %d, %s; expected 0\n",
	  n ? "BUG" : "ok", n, strerror (errno));
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  fcntl (fd, F_SETLK, &fl);
  printf ("%s l_type after F_SETLK: %d; expected F_WRLCK, %d\n",
	  fl.l_type == F_WRLCK ? "ok" : "BUG", fl.l_type, F_WRLCK);
  fl.l_type = 77;
  errno = 0;
  n = fcntl (fd, F_SETLK, &fl);
  printf ("%s F_SETLK with an l_type of 77: %d, %s; expected -1, %s\n",
	  n == -1 && errno == EINVAL ? "ok" : "BUG", n, strerror (errno),
	  strerror (EINVAL));
  unlink ("setlk_const.tmp");
  return 0;
}
