/* aio_read() on an empty pipe is in progress until there is data.  */
#include <aio.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  char buf[6] = "";
  pipe (p);
  struct aiocb cb = { .aio_fildes = p[0], .aio_buf = buf, .aio_nbytes = 5,
		      .aio_sigevent.sigev_notify = SIGEV_NONE };
  if (aio_read (&cb)) { perror ("aio_read"); return 1; }
  sleep (1);
  int err = aio_error (&cb);
  if (err == EINPROGRESS)
    puts ("ok: aio_read() on an empty pipe: EINPROGRESS");
  else
    {
      errno = 0;
      ssize_t n = aio_return (&cb);
      printf ("BUG: aio_read() on an empty pipe: aio_error() = %d, aio_return() = %zd, errno %d, expected %d (EINPROGRESS)\n",
	      err, n, errno, EINPROGRESS);
    }
  write (p[1], "hello", 5);
  sleep (1);
  printf ("after write(), buffer: \"%s\"\n", buf);
}
