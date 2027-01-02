/* A signal handler that gives back the memory of the struct aiocb, which is done.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static int fd;
static char buf[4096];
static volatile int done;
static struct aiocb *cb;
static void handler (int sig)
{
  while (aio_error (cb) == EINPROGRESS) ;
  if (aio_return (cb) != 4096) printf ("aio_return() is wrong\n");
  memset (cb, 0x55, sizeof *cb); /* Like somebody who gets the memory next.  */
  done++;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  fd = open ("uaf.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write (fd, buf, sizeof buf);
  unlink ("uaf.tmp");
  pid_t pid = fork ();
  if (!pid)
    {
      signal (SIGUSR1, handler);
      for (int i = 0; i < 300; i++)
	{
	  cb = malloc (sizeof *cb);
	  *cb = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = 4096 };
	  cb->aio_sigevent.sigev_notify = SIGEV_SIGNAL;
	  cb->aio_sigevent.sigev_signo = SIGUSR1;
	  while (aio_read (cb)) /* Cygwin might fail with EAGAIN, see rearm.c.  */
	    if (errno != EAGAIN) { perror ("aio_read"); _exit (1); }
	  while (done <= i) sched_yield ();
	  free (cb);
	}
      _exit (0);
    }
  int st;
  for (int i = 0; waitpid (pid, &st, WNOHANG) == 0; i++)
    {
      if (i == 20) { printf ("BUG: child hangs\n"); kill (pid, SIGKILL); return 0; }
      sleep (1);
    }
  if (WIFSIGNALED (st)) printf ("BUG: child: %s, expected no crash\n", strsignal (WTERMSIG (st)));
  else printf ("%s: child: exit status %d\n", st ? "BUG" : "ok", WEXITSTATUS (st));
}
