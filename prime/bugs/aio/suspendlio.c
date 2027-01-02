/* aio_suspend() on a list of lio_listio (LIO_NOWAIT, ..., sig): must return when one is done.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

#define SIZE (64 << 20)
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!fork ())
    {
      alarm (10);
      char *buf;
      posix_memalign ((void **) &buf, 65536, SIZE);
      memset (buf, 'x', SIZE);
      int fd = open ("suspendlio.tmp", O_RDWR | O_CREAT | O_TRUNC | O_DIRECT, 0600);
      if (fd < 0 || write (fd, buf, SIZE) != SIZE) { perror ("open, write"); return 1; }
      unlink ("suspendlio.tmp");
      static struct sigevent sig = { .sigev_notify = SIGEV_NONE };
      struct aiocb cb = { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = SIZE,
			  .aio_lio_opcode = LIO_READ,
			  .aio_sigevent.sigev_notify = SIGEV_NONE };
      struct aiocb *l[1] = { &cb };
      if (lio_listio (LIO_NOWAIT, l, 1, &sig)) { perror ("lio_listio"); return 1; }
      int res = aio_suspend ((const struct aiocb **) l, 1, NULL);
      int err = aio_error (&cb);
      printf ("%s: aio_suspend() without a timeout = %d, then aio_error() = %d (%s), expected 0\n",
	      err ? "BUG" : "ok", res, err, strerror (err));
      _exit (0);
    }
  int st;
  wait (&st);
  if (WIFSIGNALED (st))
    printf ("BUG: aio_suspend() still waits after 10 s: %s\n", strsignal (WTERMSIG (st)));
}
