/* One thread uses pread(), another one aio_read(), with the same descriptor.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#define SIZE 4096
static int fd;
static volatile int stop; static ssize_t r; static int e;
static volatile int where1, where2, n;
static int bad, aios, badaio; static ssize_t badn; static int bade;
static void *reader (void *arg)
{
  static char buf[SIZE];
  while (!stop && aios < 100000)
    {
      static struct aiocb cbs[100000];
#define cb cbs[aios]
      cb = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = SIZE, .aio_offset = SIZE,
			    .aio_sigevent.sigev_notify = SIGEV_NONE };
      int res, err;
      where2 = 1;
      while ((res = aio_read (&cb)) && errno == EAGAIN) ;
      where2 = 2;
      if (res) { badaio++; bade = errno; badn = -2; aios++; continue; }
      time_t t = time (NULL) + 3;
      while ((err = aio_error (&cb)) == EINPROGRESS && time (NULL) < t) ;
      if (err == EINPROGRESS) { badaio++; bade = err; badn = -3; break; }
      where2 = 3;
      ssize_t n = aio_return (&cb);
      if (n != SIZE || buf[0] != 'B') badaio++, badn = n, bade = err;
      aios++;
      usleep (1);
    }
  return NULL;
}
static void *watchdog (void *arg)
{
  sleep (20);
  printf ("BUG: still running after 20 s, main %s pread() no. %d, aio thread in %s no. %d\n", where1 == 1 ? "in" : "after", n,
	  where2 == 1 ? "aio_read()" : where2 == 2 ? "waiting for the AIO" : "aio_return()", aios);
  printf ("%d pread() were wrong, e.g. %zd, errno %d (%s); %d aio_read() were wrong, e.g. %zd, error %d\n", bad, r, e, strerror (e), badaio, badn, bade);
  _exit (1);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char buf[SIZE];
  fd = open ("mixpread.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  unlink ("mixpread.tmp");
  memset (buf, 'A', SIZE); write (fd, buf, SIZE);
  memset (buf, 'B', SIZE); write (fd, buf, SIZE);
  pthread_t t;
  pthread_create (&t, NULL, watchdog, NULL);
  pthread_create (&t, NULL, reader, NULL);
  time_t end = time (NULL) + 10;
  int ignored = 0; ;
  while (time (NULL) < end)
    {
      memset (buf, 0, SIZE);
      errno = 0;
      where1 = 1;
      ssize_t res = pread (fd, buf, SIZE, 0);
      where1 = 2;
      n++;
      if (res != SIZE || buf[0] != 'A' || buf[SIZE - 1] != 'A')
	if (!bad++) r = res, e = errno;
    }
  stop = 1;
  pthread_join (t, NULL);
  printf ("%s: %d of %d pread() were wrong, e.g. %zd, errno %d (%s); %d of %d aio_read() were wrong, e.g. %zd, error %d; expected 0\n",
	  bad || badaio ? "BUG" : "ok", bad, n, r, e, strerror (e), badaio, aios, badn, bade);
}
