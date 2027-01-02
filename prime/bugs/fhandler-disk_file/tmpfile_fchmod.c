/* fchmod() on an O_TMPFILE file turns its descriptor into a directory. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
int
main (void)
{
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("linked");
  int fd = open (".", O_TMPFILE | O_RDWR, 0600);
  write (fd, "data", 4);
  int r1 = fchmod (fd, 0644);
  fstat (fd, &st);
  errno = 0;
  int r2 = ftruncate (fd, 3), e2 = errno;
  errno = 0;
  char path[40];
  sprintf (path, "/proc/self/fd/%d", fd);
#ifdef __CYGWIN__
  int r3 = linkat (fd, "", AT_FDCWD, "linked", AT_EMPTY_PATH), e3 = errno;
#else
  int r3 = linkat (AT_FDCWD, path, AT_FDCWD, "linked", AT_SYMLINK_FOLLOW), e3 = errno;
#endif
  unlink ("linked");
  if (r1 == 0 && (!S_ISREG (st.st_mode) || r2 || r3))
    printf ("BUG: after fchmod (fd, 0644) = 0, st_mode is 0%o, ftruncate() = %d (%s), linkat() = %d (%s); expected 0100644, 0 and 0\n",
	    st.st_mode, r2, strerror (e2), r3, strerror (e3));
  else
    printf ("ok: st_mode 0%o, ftruncate() = %d, linkat() = %d\n", st.st_mode, r2, r3);
  return 0;
}
