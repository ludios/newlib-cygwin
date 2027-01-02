/* Each AIO must notify once, and the list once, after all of them are done.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define N 32
#define ROUNDS 50
static int count[N], total, lists, early;
static struct aiocb cb[N];
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static void one (union sigval v)
{
  pthread_mutex_lock (&m); count[v.sival_int]++; total++; pthread_mutex_unlock (&m);
}
static void list (union sigval v)
{
  int busy = 0;
  for (int i = 0; i < N; i++) busy += aio_error (&cb[i]) == EINPROGRESS;
  pthread_mutex_lock (&m); lists++; if (busy) early++; pthread_mutex_unlock (&m);
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int withlist = argc > 1;
  static char buf[N][4096];
  int fd = open ("twice.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write (fd, buf, sizeof buf);
  unlink ("twice.tmp");
  int twice = 0, none = 0, l0 = 0, l2 = 0;
  static struct sigevent sig = { .sigev_notify = SIGEV_THREAD, .sigev_signo = 1,
				 .sigev_notify_function = list };
  for (int r = 0; r < ROUNDS; r++)
    {
      memset (count, 0, sizeof count); lists = 0;
      struct aiocb *l[N];
      for (int i = 0; i < N; i++)
	{
	  l[i] = &cb[i];
	  cb[i] = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf[i], .aio_nbytes = 4096,
				   .aio_offset = i * 4096, .aio_lio_opcode = LIO_READ };
	  cb[i].aio_sigevent.sigev_notify = SIGEV_THREAD;
	  cb[i].aio_sigevent.sigev_signo = 1; /* Otherwise, Cygwin ignores it.  */
	  cb[i].aio_sigevent.sigev_notify_function = one;
	  cb[i].aio_sigevent.sigev_value.sival_int = i;
	}
      if (lio_listio (LIO_NOWAIT, l, N, withlist ? &sig : NULL)) { perror ("lio_listio"); return 1; }
      for (int i = 0; i < N; i++)
	for (int j = 0; j < 500 && aio_error (&cb[i]) == EINPROGRESS; j++) usleep (10000);
      usleep (100000);
      pthread_mutex_lock (&m);
      for (int i = 0; i < N; i++) { twice += count[i] > 1; none += !count[i]; }
      if (lists == 0) l0++;
      if (lists > 1) l2++;
      pthread_mutex_unlock (&m);
    }
  printf ("%s: of %d AIOs, %d notified twice, %d never, expected 0 and 0\n",
	  twice || none ? "BUG" : "ok", N * ROUNDS, twice, none);
  if (withlist)
    printf ("%s: of %d lists, %d didn't notify, %d did so more than once, %d too early, expected 0, 0, 0\n",
	    l0 || l2 || early ? "BUG" : "ok", ROUNDS, l0, l2, early);
}
