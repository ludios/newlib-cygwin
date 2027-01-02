/* aio_cancel() of an AIO that is in progress, and with a closed descriptor.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SIZE (64 << 20)
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char *buf;
  posix_memalign ((void **) &buf, 65536, SIZE);
  memset (buf, 'x', SIZE);
  int fd = open ("cancel2.tmp", O_RDWR | O_CREAT | O_TRUNC | O_DIRECT, 0600);
  if (fd < 0 || write (fd, buf, SIZE) != SIZE) { perror ("open, write"); return 1; }
  struct aiocb cb = { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = SIZE,
		      .aio_sigevent.sigev_notify = SIGEV_NONE };
  if (aio_read (&cb)) { perror ("aio_read"); return 1; }
  int res = aio_cancel (fd, &cb);
  int err = aio_error (&cb);
  printf ("%s: aio_cancel() = %d, then aio_error() = %d (%s), expected %d (AIO_NOTCANCELED)\n",
	  res != AIO_NOTCANCELED && err == EINPROGRESS ? "BUG" : "ok", res, err, strerror (err), AIO_NOTCANCELED);
  while (aio_error (&cb) == EINPROGRESS) usleep (1000);

  close (fd);
  errno = 0;
  res = aio_cancel (fd, NULL);
  printf ("%s: aio_cancel() with a closed descriptor = %d, errno %d, expected -1, %d (EBADF)\n",
	  res == -1 ? "ok" : "BUG", res, errno, EBADF);

  unlink ("cancel2.tmp");
}
