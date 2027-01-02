/* Does each SIGEV_THREAD notification leak memory?  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static volatile int calls;
static void notify (union sigval v) { __sync_fetch_and_add (&calls, 1); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char buf[1];
  int fd = open ("attrleak.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  unlink ("attrleak.tmp");
  for (int type = 0; type < 2; type++)
    {
      size_t before = 0;
      for (int i = 0; i < 1100; i++)
	{
	  if (i == 100) usleep (300000), before = mallinfo ().uordblks;
	  static struct aiocb cb;
	  memset (&cb, 0, sizeof cb);
	  cb.aio_fildes = fd; cb.aio_buf = buf; cb.aio_nbytes = 1;
	  cb.aio_sigevent.sigev_notify = type ? SIGEV_THREAD : SIGEV_NONE;
	  cb.aio_sigevent.sigev_signo = type; /* Otherwise, Cygwin ignores it.  */
	  cb.aio_sigevent.sigev_notify_function = notify;
	  int c = calls;
	  while (aio_write (&cb)) ;
	  while (aio_error (&cb) == EINPROGRESS) sched_yield ();
	  while (type && calls == c) usleep (1);
	  aio_return (&cb);
	  while (!type && 0) ;
	}
      usleep (300000);
      size_t after = mallinfo ().uordblks;
      printf ("%s: 1000 AIOs with %s: %zu bytes more in use\n", type && after - before > 20000 ? "BUG" : "ok",
	      type ? "SIGEV_THREAD" : "SIGEV_NONE", after - before);
    }
}
