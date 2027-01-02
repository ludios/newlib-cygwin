/* Many threads call an aio function for the first time at once.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>

#define T 24 /* "warm" as the 2nd argument initializes it before */
static int fd;
static volatile int go, ready;
static void *thread (void *arg)
{
  static char buf[1];
  static struct aiocb cbs[T]; /* static, so that later uses do no harm */
#define cb cbs[(long) arg]
  cb = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = 1, .aio_sigevent.sigev_notify = SIGEV_NONE };
  __sync_fetch_and_add (&ready, 1);
  while (!go) ;
  for (volatile int i = 0; i < (long) arg * 2000; i++) ;
  if (aio_read (&cb)) return arg;
  while (aio_error (&cb) == EINPROGRESS) sched_yield ();
  usleep (10000); /* rearm.c */
  return NULL;
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  fd = open ("init.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  unlink ("init.tmp");
  write (fd, "x", 1);
  time_t end = time (NULL) + (argc > 1 ? atoi (argv[1]) : 15);
  int n = 0, hang = 0;
  while (time (NULL) < end && (!hang || argc > 3))
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  pthread_t t[T];
	  if (argc > 2)
	    {
	      static struct aiocb cb0;
	      static char b[1];
	      cb0.aio_fildes = fd; cb0.aio_buf = b; cb0.aio_nbytes = 1;
	      aio_read (&cb0);
	      while (aio_error (&cb0) == EINPROGRESS) sched_yield ();
	    }
	  for (long i = 0; i < T; i++) pthread_create (&t[i], NULL, thread, (void *) i);
	  while (ready < T) usleep (1);
	  go = 1;
	  for (int i = 0; i < T; i++) pthread_join (t[i], NULL);
	  _exit (0);
	}
      n++;
      int st;
      for (int i = 0; waitpid (pid, &st, WNOHANG) == 0; i++)
	{
	  if (i == 300) { hang++; printf ("process %d hangs\n", n); kill (pid, SIGKILL); waitpid (pid, &st, 0); break; }
	  usleep (10000);
	}
      if (!hang && WIFSIGNALED (st)) { hang++; printf ("%s\n", strsignal (WTERMSIG (st))); }
    }
  printf ("%s: %d of %d processes hung or crashed when %d threads called aio_read() at once, expected 0\n", hang ? "BUG" : "ok", hang, n, T);
}
