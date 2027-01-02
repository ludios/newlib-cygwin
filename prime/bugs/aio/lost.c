/* The result of a queued AIO must not get lost: aio_return() == aio_nbytes.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sched.h>
#include <time.h>

#define N 32
#define SIZE 4096
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int rounds = argc > 1 ? atoi (argv[1]) : 10000;
  static struct aiocb cb[N];
  static char *buf[N];
  int fd = open ("lost.tmp", O_RDWR | O_CREAT | O_TRUNC | O_DIRECT, 0600);
  if (fd < 0) { perror ("open"); return 1; }
  unlink ("lost.tmp");
  for (int i = 0; i < N; i++)
    {
      posix_memalign ((void **) &buf[i], 65536, SIZE);
      memset (buf[i], 'x', SIZE);
      if (write (fd, buf[i], SIZE) != SIZE) { perror ("write"); return 1; }
    }
  int wrong = 0; ssize_t w = SIZE;
  time_t end = time (NULL) + 20;
  int round;
  for (round = 0; round < rounds && time (NULL) < end; round++)
    {
      for (int i = 0; i < N; i++)
	{
	  cb[i] = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf[i], .aio_nbytes = SIZE, .aio_offset = (off_t) i * SIZE,
				   .aio_sigevent.sigev_notify = SIGEV_NONE };
	  while (aio_read (&cb[i])) if (errno != EAGAIN) { perror ("aio_read"); return 1; }
	}
      for (int i = 0; i < N; i++)
	while (aio_error (&cb[i]) == EINPROGRESS) sched_yield ();
      for (int i = 0; i < N; i++)
	{
	  ssize_t ret = aio_return (&cb[i]);
	  if (ret != SIZE) wrong++, w = ret;
	}
    }
  printf ("%s: %d of %d reads had a wrong aio_return(), such as %zd, expected %d\n",
	  wrong ? "BUG" : "ok", wrong, N * round, w, SIZE);
}
