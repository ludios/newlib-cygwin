/* shortwrite.c: the first write() looks at 12 bytes, even if it got less. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/mman.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  errno = 0;
  int fd = open ("/dev/dsp", O_WRONLY);
  int res = write (fd, NULL, 0);
  printf ("%s: write (fd, NULL, 0) returned %d, errno %d; expected 0\n", res ? "BUG" : "ok", res, errno);
  close (fd);
  char *p = mmap (NULL, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  mprotect (p + 0x10000, 0x10000, PROT_NONE);
  memcpy (p + 0x10000 - 4, "RIFF", 4);
  errno = 0;
  res = write (open ("/dev/dsp", O_WRONLY), p + 0x10000 - 4, 4);
  printf ("%s: write (fd, \"RIFF\", 4) at the end of a page returned %d, errno %d; expected 4\n", res != 4 ? "BUG" : "ok", res, errno);
  return 0;
}
