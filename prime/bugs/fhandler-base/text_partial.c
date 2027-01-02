/* write() in text mode that only succeeds in part */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#ifdef __CYGWIN__
#include <io.h>
#else
#define setmode(fd, mode) 0
#endif

static char b[200000];

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  pipe (p);
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  fcntl (p[1], F_SETFL, O_NONBLOCK);
  setmode (p[1], O_TEXT);
  memset (b, 'x', sizeof b);
  errno = 0;
  long n = write (p[1], b, sizeof b), got = 0, r;
  int e = errno;
  while ((r = read (p[0], b, sizeof b)) > 0)
    got += r;
  printf ("%s write () of %zu bytes to a nonblocking pipe: %ld, %s; "
	  "but %ld bytes are in the pipe\n",
	  n == got ? "ok" : "BUG", sizeof b, n, strerror (e), got);
  return 0;
}
