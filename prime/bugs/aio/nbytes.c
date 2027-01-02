/* aio_read() must not change aio_nbytes, so the next one can use it again.  */
#include <aio.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  static char buf[100];
  pipe (p);
  struct aiocb cb = { .aio_fildes = p[0], .aio_buf = buf, .aio_nbytes = 99,
		      .aio_sigevent.sigev_notify = SIGEV_NONE };
  const char *msg[2] = { "hi", "hello world" };
  for (int i = 0; i < 2; i++)
    {
      memset (buf, 0, sizeof buf);
      write (p[1], msg[i], strlen (msg[i]));
      if (aio_read (&cb)) { perror ("aio_read"); return 1; }
      sleep (1);
      ssize_t n = aio_return (&cb);
      printf ("%s: read %zd bytes \"%s\", aio_nbytes = %zu, expected %zu, \"%s\", 99\n",
	      cb.aio_nbytes == 99 ? "ok" : "BUG", n, buf, cb.aio_nbytes, strlen (msg[i]), msg[i]);
    }
}
