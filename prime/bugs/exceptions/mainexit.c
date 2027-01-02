/* Signals for a process whose main thread has called pthread_exit() */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static void *thr (void *a) { for (;;) sleep (1); }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int sigs[] = { SIGKILL, SIGTERM, SIGSTOP, SIGTSTP };
  for (int i = 0; i < 4; i++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  pthread_t t;
	  pthread_create (&t, 0, thr, 0);
	  pthread_exit (0);
	}
      int st = 0, k;
      usleep (500000);
      kill (pid, sigs[i]);
      for (k = 0; k < 30 && waitpid (pid, &st, WNOHANG | WUNTRACED) != pid; k++) usleep (100000);
      if (k == 30) printf ("BUG: signal %d has no effect\n", sigs[i]);
      else printf ("ok: signal %d, status 0x%x\n", sigs[i], st);
      kill (pid, SIGKILL);
    }
  return 0;
}
