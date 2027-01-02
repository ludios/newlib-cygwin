/* After 8 failed aio_read()s, no AIO works anymore.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char buf[100];
  int fd = open ("slotleak.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  int wr = open ("slotleak.tmp", O_WRONLY);
  write (fd, buf, sizeof buf);
  static struct aiocb bad[8];
  for (int i = 0; i < 8; i++)
    {
      bad[i] = (struct aiocb) { .aio_fildes = wr, .aio_buf = buf, .aio_nbytes = sizeof buf };
      errno = 0;
      int res = aio_read (&bad[i]);
      int e = errno;
      usleep (100000);
      int err = aio_error (&bad[i]);
      if (i == 0)
	printf ("%s: aio_read() on a write-only descriptor = %d, errno %d, then aio_error() = %d (%s)\n",
		err == EINPROGRESS ? "BUG" : "ok", res, e, err, strerror (err));
    }
  static struct aiocb cb;
  cb = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = sizeof buf };
  int res = aio_read (&cb), err = EINPROGRESS;
  for (int i = 0; i < 300 && (err = aio_error (&cb)) == EINPROGRESS; i++) usleep (10000);
  printf ("%s: good aio_read() after 8 bad ones = %d, aio_error() after up to 3 s = %d (%s), expected 0\n",
	  err ? "BUG" : "ok", res, err, strerror (err));
  unlink ("slotleak.tmp");
}
