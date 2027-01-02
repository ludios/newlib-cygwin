/* SIGEV_THREAD without sigev_signo, as usual.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static volatile int called;
static void notify (union sigval v) { called = v.sival_int; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char buf[100];
  int fd = open ("thread0.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  struct aiocb cb = { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = sizeof buf };
  cb.aio_sigevent.sigev_notify = SIGEV_THREAD;
  cb.aio_sigevent.sigev_notify_function = notify;
  cb.aio_sigevent.sigev_value.sival_int = 7;
  aio_write (&cb);
  for (int i = 0; i < 200 && !called; i++) usleep (10000);
  int err = aio_error (&cb);
  printf ("%s: SIGEV_THREAD with sigev_signo = 0: aio_error() = %d, aio_return() = %zd, function called with %d, expected 7\n",
	  called == 7 ? "ok" : "BUG", err, aio_return (&cb), called);
  unlink ("thread0.tmp");
}
