/* pread() in one thread, aio_read() in another one, with the same descriptor */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <aio.h>
#define N 2000
static int fd;
static volatile int stop, calls, failed;
static ssize_t result;
static int error;
static void *
reader (void *arg)
{
  char buf[4096];
  while (!stop && !failed)
    {
      errno = 0;
      calls++;
      result = pread (fd, buf, 4096, 4096);
      error = errno;
      failed = result != 4096 || buf[0] != 1;
    }
  return NULL;
}
int
main (void)
{
  static char buf[4096];
  static struct aiocb cb[1000];
  setvbuf (stdout, NULL, _IONBF, 0);
  fd = open ("aio", O_CREAT | O_RDWR | O_TRUNC, 0600);
  for (int i = 0; i < 64; i++)
    {
      memset (buf, i, 4096);
      write (fd, buf, 4096);
    }
  pthread_t t;
  pthread_create (&t, NULL, reader, NULL);
  int i;
  for (i = 0; i < 1000 && !failed; i++)
    {
      struct aiocb *a = &cb[i];
      a->aio_fildes = fd;
      a->aio_buf = buf;
      a->aio_nbytes = 4096;
      a->aio_sigevent.sigev_notify = SIGEV_NONE;
      if (aio_read (a))
	break;
      for (int k = 0; k < 1000 && aio_error (a) == EINPROGRESS && !failed; k++)
	usleep (1000);
    }
  stop = 1;
  pthread_join (t, NULL);
  unlink ("aio");
  if (failed)
    printf ("BUG: call %d of pread() = %zd (errno %d), while another thread called aio_read() %d times; expected 4096\n",
	    calls, result, error, i);
  else
    printf ("ok: pread() worked %d times, while another thread called aio_read() %d times\n", calls, i);
  return 0;
}
