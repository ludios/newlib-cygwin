/* open () of a directory with O_RDWR must fail with EISDIR. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int w = open ("/dev/disk", O_WRONLY), we = errno;
  errno = 0;
  int rw = open ("/dev/disk", O_RDWR), rwe = errno;
  printf ("O_WRONLY: %d (%s), O_RDWR: %d (%s)\n", w, strerror (we), rw,
	  strerror (rwe));
  if (rw >= 0)
    printf ("BUG: open (\"/dev/disk\", O_RDWR) = %d, expected -1 and EISDIR\n",
	    rw);
  else
    printf ("ok\n");
  return 0;
}
