/* pread() while aio_read()s with the same descriptor are in progress.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define SIZE 4096
#define N 32
#define ROUNDS 500
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char buf[SIZE], abuf[N][SIZE];
  static struct aiocb cb[N];
  int fd = open ("mixpread.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  unlink ("mixpread.tmp");
  memset (buf, 'A', SIZE);
  write (fd, buf, SIZE);
  int n = 0, bad = 0, e = 0, abad = 0, ae = 0, total = 0;
  ssize_t r = 0;
  for (int i = 0; i < ROUNDS && abad < 8; i++)
    {
      int errs[N] = { 0 };
      for (int j = 0; j < N; j++)
	{
	  cb[j] = (struct aiocb) { .aio_fildes = fd, .aio_buf = abuf[j], .aio_nbytes = SIZE,
				   .aio_sigevent.sigev_notify = SIGEV_NONE };
	  for (int k = 0; aio_read (&cb[j]); k++) /* EAGAIN: see rearm.c */
	    if (errno != EAGAIN || k > 100) { errs[j] = errno; break; }
	    else usleep (10000);
	}
      for (int j = 0; j < 20; j++)
	{
	  memset (buf, 0, SIZE);
	  errno = 0;
	  ssize_t res = pread (fd, buf, SIZE, 0);
	  n++;
	  if ((res != SIZE || buf[0] != 'A' || buf[SIZE - 1] != 'A') && !bad++)
	    r = res, e = errno;
	}
      for (int j = 0; j < N; j++, total++)
	{
	  int err = errs[j];
	  if (!err)
	    for (int k = 0; (err = aio_error (&cb[j])) == EINPROGRESS && k < 100; k++)
	      usleep (10000);
	  if ((err || aio_return (&cb[j]) != SIZE) && !abad++)
	    ae = err;
	}
    }
  printf ("%s: %d of %d pread() were wrong, e.g. %zd, errno %d (%s); %d of %d aio_read(), e.g. error %d; expected 0\n",
	  bad || abad ? "BUG" : "ok", bad, n, r, e, strerror (e), abad, total, ae);
}
