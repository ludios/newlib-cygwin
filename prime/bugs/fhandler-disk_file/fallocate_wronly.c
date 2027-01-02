/* posix_fallocate() on a descriptor of a sparse file opened with O_WRONLY */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
int
main (void)
{
  static char buf[4 * 65536], back[4 * 65536];
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("fw", O_CREAT | O_RDWR | O_TRUNC, 0600);
  memset (buf, 'd', sizeof buf);
  write (fd, buf, sizeof buf);
  ftruncate (fd, 1 << 20);
  /* Make the file sparse, as with a hole at its end. */
  fallocate (fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, 1 << 19, 1 << 19);
  close (fd);
  fd = open ("fw", O_WRONLY);
  int res = posix_fallocate (fd, 0, 1 << 20);
  close (fd);
  fd = open ("fw", O_RDONLY);
  read (fd, back, sizeof back);
  close (fd);
  unlink ("fw");
  int bad = 0;
  long first = -1;
  for (long i = 0; i < sizeof back; i++)
    if (back[i] != 'd' && !bad++)
      first = i;
  if (bad)
    printf ("BUG: posix_fallocate() = %d set %d bytes of the data to 0, the first one at offset %ld; expected no change\n", res, bad, first);
  else
    printf ("ok: posix_fallocate() = %d, and the data is unchanged\n", res);
  return 0;
}
