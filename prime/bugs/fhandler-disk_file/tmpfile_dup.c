/* pread() in a child or on a duplicate of an O_TMPFILE descriptor deletes the
   file, so that it can't be linked anymore. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/wait.h>
int
main (void)
{
  char c, path[40];
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("linked");
  int fd = open (".", O_TMPFILE | O_RDWR, 0600);
  write (fd, "data", 4);
  if (!fork ())
    _exit (pread (fd, &c, 1, 0) != 1);
  wait (NULL);
  sprintf (path, "/proc/self/fd/%d", fd);
  errno = 0;
  int res = linkat (AT_FDCWD, path, AT_FDCWD, "linked", AT_SYMLINK_FOLLOW);
  unlink ("linked");
  printf ("%s: after pread() in a child, linkat() of the O_TMPFILE file = %d (%s); expected 0\n",
	  res ? "BUG" : "ok", res, strerror (errno));
  errno = 0;
  return 0;
}
