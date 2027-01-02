/* aio_fsync(): status, notification, and the writes before it.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SIZE (64 << 20)
static volatile int got;
static void handler (int sig) { got++; }
static int wait_for (struct aiocb *cb)
{
  int err;
  for (int i = 0; i < 500 && (err = aio_error (cb)) == EINPROGRESS; i++) usleep (10000);
  return err;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGUSR1, handler);
  char *buf;
  posix_memalign ((void **) &buf, 65536, SIZE);
  memset (buf, 'x', SIZE);
  int fd = open ("fsync.tmp", O_RDWR | O_CREAT | O_TRUNC | O_DIRECT, 0600);
  if (fd < 0 || write (fd, buf, SIZE) != SIZE) { perror ("open, write"); return 1; }
  unlink ("fsync.tmp");

  struct aiocb cb = { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = 4096,
		      .aio_sigevent.sigev_notify = SIGEV_SIGNAL, .aio_sigevent.sigev_signo = SIGUSR1 };
  aio_write (&cb);
  int err = wait_for (&cb);
  printf ("aio_write: aio_error() = %d, aio_return() = %zd\n", err, aio_return (&cb));
  usleep (200000);
  got = 0;
  int res = aio_fsync (O_SYNC, &cb);
  err = wait_for (&cb);
  ssize_t ret = aio_return (&cb);
  printf ("%s: aio_fsync() with the same struct aiocb = %d, aio_error() = %d (%s), aio_return() = %zd, expected 0, 0, 0\n",
	  err || ret ? "BUG" : "ok", res, err, strerror (err), ret);
  for (int i = 0; i < 20 && !got; i++) usleep (100000);
  printf ("%s: aio_fsync(): %d signals after up to 2 s, expected 1\n", got == 1 ? "ok" : "BUG", got);

  static struct aiocb wr[32];
  for (int i = 0; i < 32; i++)
    {
      wr[i] = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = SIZE / 16,
			       .aio_offset = i * (SIZE / 16), .aio_sigevent.sigev_notify = SIGEV_NONE };
      aio_write (&wr[i]);
    }
  struct aiocb sy = { .aio_fildes = fd, .aio_sigevent.sigev_notify = SIGEV_NONE };
  aio_fsync (O_SYNC, &sy);
  while ((err = aio_error (&sy)) == EINPROGRESS) ;
  int busy = 0;
  for (int i = 0; i < 32; i++) busy += aio_error (&wr[i]) == EINPROGRESS;
  printf ("%s: 32 aio_write(), aio_fsync(): when the latter is done, %d writes are in progress, expected 0\n",
	  busy ? "BUG" : "ok", busy);
  for (int i = 0; i < 32; i++) wait_for (&wr[i]);
}
