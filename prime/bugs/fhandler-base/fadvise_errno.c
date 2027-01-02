/* posix_fadvise() must return an error number, not -1 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

static void
try (const char *what, int fd, int expected)
{
  errno = 0;
  int n = posix_fadvise (fd, 0, 0, POSIX_FADV_SEQUENTIAL);
  printf ("%s posix_fadvise (%s): %d (%s); expected %d (%s)\n",
	  n == expected ? "ok" : "BUG", what, n, strerror (n), expected,
	  strerror (expected));
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  pipe (p);
  try ("pipe", p[0], ESPIPE);
  try ("/dev/null", open ("/dev/null", O_RDONLY), 0);
  return 0;
}
