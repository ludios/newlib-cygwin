/* Two threads call setproctitle() at the same time: it frees the old title
   without a lock, so both can free the same block of the cygheap.  */
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void *
titles (void *arg)
{
  for (int i = 0; i < 20000; i++)
    setproctitle ("thread %d", (int) (long) arg);
  return NULL;
}

int
main (int argc, char **argv)
{
  int n = argc > 1 ? atoi (argv[1]) : 2, st = 0, ms;
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      pthread_t t[16];
      for (long i = 0; i < n; i++)
	pthread_create (&t[i], NULL, titles, (void *) i);
      for (int i = 0; i < n; i++)
	pthread_join (t[i], NULL);
      /* Use the cygheap.  */
      for (int i = 0; i < 300; i++)
	if (open ("/dev/null", O_RDONLY) < 0)
	  _exit (2);
      _exit (0);
    }
  for (ms = 0; waitpid (pid, &st, WNOHANG) == 0 && ms < 10000; ms += 10)
    usleep (10000);
  printf ("%s setproctitle() in %d threads at the same time: the process %s "
	  "(status %#x); expected: exits with status 0\n",
	  st || ms >= 10000 ? "BUG" : "ok", n,
	  ms >= 10000 ? "hangs" : WIFSIGNALED (st) ? "crashes" : "exits", st);
  /* If it hangs, SIGKILL doesn't always help, so don't wait.  */
  kill (pid, SIGKILL);
  _exit (0);
}
