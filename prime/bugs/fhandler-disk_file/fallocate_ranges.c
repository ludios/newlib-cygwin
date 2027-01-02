/* posix_fallocate() on a sparse file with more than 4096 pieces of data */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#define N 4200			/* pieces of 1 byte, each uses 64 KB on the disk */
#define STEP (128 * 1024L)
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("sparse", O_RDWR | O_CREAT | O_TRUNC, 0600);
  fallocate (fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, 0, 1);
  ftruncate (fd, N * STEP);
  int fd2 = open ("sparse", O_RDWR);	/* knows that the file is sparse */
  for (long i = 0; i < N; i++)
    pwrite (fd2, "data", 4, i * STEP);
  int res = posix_fallocate (fd2, 0, N * STEP);
  int bad = 0;
  long first = -1;
  char buf[5] = { 0 }, shown[5] = { 0 };
  for (long i = 0; i < N; i++)
    if (pread (fd2, buf, 4, i * STEP) != 4 || memcmp (buf, "data", 4))
      if (!bad++)
	first = i, memcpy (shown, buf, 4);
  close (fd);
  close (fd2);
  unlink ("sparse");
  if (bad)
    printf ("BUG: posix_fallocate() = %d changed %d of %d pieces of data, first number %ld, which begins with byte 0x%02x; expected 'd' (0x64)\n",
	    res, bad, N, first, shown[0]);
  else
    printf ("ok: posix_fallocate() = %d, and all data is still there\n", res);
  return 0;
}
