/* Reuse 32 struct aiocbs for a second round of reads: an AIO must not count as
   done before its data is there.  (O_DIRECT makes the reads slow.)  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define N 32
#define SIZE (4 << 20)
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static struct aiocb cb[N];
  static char *buf[N];
  int fd = open ("stale.tmp", O_RDWR | O_CREAT | O_TRUNC | O_DIRECT, 0600);
  if (fd < 0) { perror ("open"); return 1; }
  unlink ("stale.tmp");
  for (int i = 0; i < N; i++)
    {
      posix_memalign ((void **) &buf[i], 65536, SIZE);
      memset (buf[i], 'x', SIZE);
      if (write (fd, buf[i], SIZE) != SIZE) { perror ("write"); return 1; }
      cb[i].aio_fildes = fd;
      cb[i].aio_buf = buf[i];
      cb[i].aio_nbytes = SIZE;
      cb[i].aio_offset = (off_t) i * SIZE;
      cb[i].aio_sigevent.sigev_notify = SIGEV_NONE;
    }
  int bad = 0, total = 0;
  for (int round = 1; round <= 10; round++)
    {
      int left = N, done[N] = { 0 };
      for (int i = 0; i < N; i++)
	memset (buf[i], 0, SIZE);
      for (int i = 0; i < N; i++)
	if (aio_read (&cb[i])) { perror ("aio_read"); return 1; }
      while (left)
	for (int i = 0; i < N; i++)
	  if (!done[i] && aio_error (&cb[i]) != EINPROGRESS)
	    {
	      int early = *(volatile char *) &buf[i][SIZE - 1] != 'x';
	      ssize_t n = aio_return (&cb[i]);
	      if (early && !bad++)
		printf ("round %d, AIO %d: aio_error() = 0, aio_return() = %zd, but the end of the buffer is still empty\n", round, i, n);
	      done[i] = 1, left--, total++;
	    }
      usleep (300000);
    }
  printf ("%s: %d of %d reads were reported as done before their data was there, expected 0\n", bad ? "BUG" : "ok", bad, total);
}
