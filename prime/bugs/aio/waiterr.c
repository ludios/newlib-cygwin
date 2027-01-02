/* lio_listio (LIO_WAIT) fails with EIO if one of the AIOs failed.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char buf[100];
  int fd = open ("waiterr.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0600);
  unlink ("waiterr.tmp");
  struct aiocb cb = { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = 100, .aio_lio_opcode = LIO_READ,
		      .aio_sigevent.sigev_notify = SIGEV_NONE };
  struct aiocb *l[1] = { &cb };
  errno = 0;
  int res = lio_listio (LIO_WAIT, l, 1, NULL), e = errno, err = aio_error (&cb);
  printf ("%s: lio_listio (LIO_WAIT) with a read that fails = %d, errno %d (%s), aio_error() = %d, expected -1, %d, %d\n",
	  res == -1 && e == EIO ? "ok" : "BUG", res, e, strerror (e), err, EIO, EBADF);
}
