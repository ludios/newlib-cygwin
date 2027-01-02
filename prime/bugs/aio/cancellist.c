/* If aio_cancel() cancels an AIO of a list, the list must still notify.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define N 24 /* more than the C library works on at a time */
static volatile int done;
static void handler (int sig) { done++; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGUSR1, handler);
  static char buf[N][1];
  static struct aiocb cb[N];
  static struct sigevent sig = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
  struct aiocb *l[N];
  int p[N][2];
  for (int i = 0; i < N; i++)
    {
      pipe (p[i]);
      cb[i] = (struct aiocb) { .aio_fildes = p[i][0], .aio_buf = buf[i], .aio_nbytes = 1,
			       .aio_lio_opcode = LIO_READ, .aio_sigevent.sigev_notify = SIGEV_NONE };
      l[i] = &cb[i];
    }
  if (lio_listio (LIO_NOWAIT, l, N, &sig)) { perror ("lio_listio"); return 1; }
  sleep (1);
  int res = aio_cancel (p[N - 1][0], &cb[N - 1]);
  for (int i = 0; i < N - 1; i++) write (p[i][1], "x", 1);
  for (int i = 0; i < 30 && !done; i++) usleep (100000);
  int busy = 0;
  for (int i = 0; i < N; i++) busy += aio_error (&cb[i]) == EINPROGRESS;
  printf ("%s: aio_cancel() = %d, aio_error() = %d (%s), %d AIOs in progress, %d signals of the list, expected 1\n",
	  done == 1 ? "ok" : "BUG", res, aio_error (&cb[N - 1]), strerror (aio_error (&cb[N - 1])), busy, done);
}
