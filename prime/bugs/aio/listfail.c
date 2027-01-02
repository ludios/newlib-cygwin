/* lio_listio(): the list must also notify if one of its AIOs fails, is
   cancelled or is a LIO_NOP.  */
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
static struct sigevent sig = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
static char buf[4096];
static int fd;
static void try (const char *what, struct aiocb *a, struct aiocb *b)
{
  struct aiocb *l[2] = { a, b };
  done = 0;
  int res = lio_listio (LIO_NOWAIT, l, 2, &sig), e = errno;
  for (int i = 0; i < 20 && !done; i++) usleep (100000);
  printf ("%s: %s: lio_listio() = %d, errno %d, aio_error() %d and %d, %d signals after up to 2 s, expected 1\n",
	  done == 1 ? "ok" : "BUG", what, res, res ? e : 0, aio_error (a), aio_error (b), done);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGUSR1, handler);
  fd = open ("listfail.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write (fd, buf, sizeof buf);
  unlink ("listfail.tmp");
  int closed = dup (fd);
  close (closed);
#define CB(FD, OP) { .aio_fildes = FD, .aio_buf = buf, .aio_nbytes = 100, .aio_lio_opcode = OP, \
			       .aio_sigevent.sigev_notify = SIGEV_NONE }
  static struct aiocb cb[8];
  struct aiocb init[] = { CB (fd, LIO_READ), CB (fd, LIO_READ), CB (closed, LIO_READ), CB (fd, LIO_READ),
  CB (fd, LIO_READ), CB (fd, LIO_NOP), CB (fd, LIO_NOP), CB (fd, LIO_NOP) };
  memcpy (cb, init, sizeof cb);
  try ("2 reads", &cb[0], &cb[1]);
  try ("closed descriptor, read", &cb[2], &cb[3]);
  try ("read, LIO_NOP", &cb[4], &cb[5]);
  try ("LIO_NOP, LIO_NOP", &cb[6], &cb[7]);
}
