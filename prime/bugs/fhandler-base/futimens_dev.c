/* futimens() and utimensat() on devices and pipes */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>

static void
check (const char *what, int n)
{
  printf ("%s %s: %d, %s; expected 0\n", n ? "BUG" : "ok", what, n,
	  strerror (errno));
  errno = 0;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  pipe (p);
  errno = 0;
  check ("utimensat (\"/dev/null\", NULL)",
	 utimensat (AT_FDCWD, "/dev/null", NULL, 0));
  check ("futimens (pipe, NULL)", futimens (p[0], NULL));
  return 0;
}
