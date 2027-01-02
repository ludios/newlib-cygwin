/* openpty() fails with ENOENT, whatever the reason.  */
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int
main (void)
{
  int m, s, fd, last, ret, err;
  setvbuf (stdout, NULL, _IONBF, 0);
  while ((fd = open ("/dev/null", O_RDONLY)) >= 0)
    last = fd;
  err = errno;
  printf ("   open() after %d descriptors: %s\n", last + 1, strerror (err));
  for (int i = 0; i < 2; i++)
    {
      errno = 0;
      ret = openpty (&m, &s, NULL, NULL, NULL);
      err = errno;
      printf ("%s openpty() with %d free descriptors: %d, %s; expected -1, %s\n",
	      ret == -1 && err == EMFILE ? "ok" : "BUG", i, ret, strerror (err),
	      strerror (EMFILE));
      close (last);
    }
  return 0;
}
