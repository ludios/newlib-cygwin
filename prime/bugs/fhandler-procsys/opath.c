/* open() with O_PATH must work on everything that exists, and without it, EBADF
   makes no sense.  */
#include "nt.h"

static void
test (const char *p, int flags, const char *name)
{
  struct stat st;
  errno = 0;
  int r = lstat (p, &st), fd = open (p, flags), err = errno;
  if (flags & O_PATH)
    printf ("%s: lstat (\"%s\") returns %d, open (..., %s) %s (%s), expected: works\n", fd < 0 ? "BUG" : "ok", p, r, name, fd < 0 ? "fails" : "works", strerror (err));
  else
    printf ("%s: lstat (\"%s\") returns %d, open (..., %s) %s (%s), expected e.g. ENXIO\n", fd < 0 && err == EBADF ? "BUG" : "ok", p, r, name, fd < 0 ? "fails" : "works", strerror (err));
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("/proc/self", O_PATH | O_NOFOLLOW, "O_PATH | O_NOFOLLOW");
  test ("/proc/sys/DosDevices", O_PATH | O_NOFOLLOW, "O_PATH | O_NOFOLLOW");
  test ("/proc/sys/GLOBAL??/GLOBALROOT", O_PATH | O_NOFOLLOW, "O_PATH | O_NOFOLLOW");
  test ("/proc/sys/REGISTRY", O_PATH, "O_PATH");
  test ("/proc/sys/REGISTRY", O_RDONLY, "O_RDONLY");
}
