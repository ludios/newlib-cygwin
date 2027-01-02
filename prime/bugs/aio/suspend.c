/* aio_suspend() and lio_listio(LIO_WAIT) must wait until an AIO is done.
   O_DIRECT only makes the AIO slow enough to see that they don't.  */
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
  int fd = open ("suspend.tmp", O_RDWR | O_CREAT | O_TRUNC | O_DIRECT, 0600);
  if (fd < 0 || write (fd, buf, SIZE) != SIZE) { perror ("open, write"); return 1; }
  struct aiocb cb = { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = SIZE,
		      .aio_lio_opcode = LIO_READ,
		      .aio_sigevent.sigev_notify = SIGEV_NONE };
  const struct aiocb *list[1] = { &cb };

  if (aio_read (&cb)) { perror ("aio_read"); return 1; }
  int res = aio_suspend (list, 1, NULL);
  int err = aio_error (&cb);
  printf ("%s: aio_suspend() without a timeout = %d, then aio_error() = %d (%s), expected 0\n",
	  err ? "BUG" : "ok", res, err, strerror (err));
  while (aio_error (&cb) == EINPROGRESS) usleep (1000);
  printf ("aio_return = %zd\n", aio_return (&cb));

  struct aiocb *l2[1] = { &cb };
  res = lio_listio (LIO_WAIT, l2, 1, NULL);
  err = aio_error (&cb);
  printf ("%s: lio_listio (LIO_WAIT) = %d, then aio_error() = %d (%s), expected 0\n",
	  err ? "BUG" : "ok", res, err, strerror (err));
  while (aio_error (&cb) == EINPROGRESS) usleep (1000);
  printf ("aio_return = %zd\n", aio_return (&cb));
  unlink ("suspend.tmp");
}
