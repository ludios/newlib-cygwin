/* After a list is done, use its struct aiocbs for plain aio_read()s.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile int done;
static void handler (int sig) { done++; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGUSR1, handler);
  static char buf[4096];
  int fd = open ("liststale.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write (fd, buf, sizeof buf);
  unlink ("liststale.tmp");
  static struct aiocb cb[2];
  struct aiocb *l[2];
  for (int i = 0; i < 2; i++)
    {
      l[i] = &cb[i];
      cb[i] = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = 100, .aio_lio_opcode = LIO_READ,
			       .aio_sigevent.sigev_notify = SIGEV_NONE };
    }
  static struct sigevent sig = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
  if (lio_listio (LIO_NOWAIT, l, 2, &sig)) { perror ("lio_listio"); return 1; }
  while (!done) usleep (10000);
  usleep (100000);

  /* The freed memory now belongs to one of these.  */
  int *mine[100];
  for (int i = 0; i < 100; i++) { mine[i] = malloc (16); memset (mine[i], 0, 16); mine[i][0] = 1000; }
  for (int i = 0; i < 2; i++)
    {
      aio_return (&cb[i]);
      if (aio_read (&cb[i])) perror ("aio_read");
      while (aio_error (&cb[i]) == EINPROGRESS) usleep (10000);
    }
  usleep (100000);
  int bad = 0;
  for (int i = 0; i < 100; i++)
    if (mine[i][0] != 1000)
      bad++, printf ("BUG: aio_read() changed my malloc()ed memory: %d, expected 1000\n", mine[i][0]);
  if (!bad) printf ("ok: memory unchanged\n");
}
