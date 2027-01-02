/* Start the next AIO with the same struct aiocb as soon as one is done: in
   the signal handler, and after polling aio_error().  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define N 200
static struct aiocb cb;
static char buf[4096];
static volatile int calls, again, last;
static void handler (int sig)
{
  if (aio_error (&cb) == EINPROGRESS) return;
  aio_return (&cb);
  if (++calls >= N) return;
  while (aio_read (&cb))
    {
      last = errno;
      again++;
      if (errno != EAGAIN || again > 1000000) return;
    }
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGUSR1, handler);
  int fd = open ("rearm.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write (fd, buf, sizeof buf);
  unlink ("rearm.tmp");
  cb = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = 4096,
			.aio_sigevent.sigev_notify = SIGEV_SIGNAL, .aio_sigevent.sigev_signo = SIGUSR1 };
  aio_read (&cb);
  for (int i = 0; i < 2000 && calls < N; i++) usleep (10000);
  printf ("%s: in the handler: %d signals, aio_read() failed %d times, last errno %d (%s), expected 0 failures\n",
	  again ? "BUG" : "ok", calls, again, last, strerror (last));

  int fail = 0, tries = 0;
  cb.aio_sigevent.sigev_notify = SIGEV_NONE;
  cb.aio_sigevent.sigev_signo = 0;
  for (int i = 0; i < 20000; i++)
    {
      if (aio_read (&cb)) { if (errno == EAGAIN) fail++; else perror ("aio_read"); while (aio_read (&cb)) ; }
      while (aio_error (&cb) == EINPROGRESS) ;
      aio_return (&cb);
      tries++;
    }
  printf ("%s: after polling: aio_read() failed with EAGAIN %d times of %d, expected 0\n", fail ? "BUG" : "ok", fail, tries);
}
