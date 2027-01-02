/* A computing process that gets timer signals, while other processes keep the
   CPUs busy, must not crash. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile int ticks;
static void handler (int sig) { ticks++; }

int main (int argc, char **argv)
{
  int seconds = argc > 1 ? atoi (argv[1]) : 15;
  setvbuf (stdout, NULL, _IONBF, 0);
  int n = sysconf (_SC_NPROCESSORS_ONLN) * 2;
  pid_t busy[256];
  for (int i = 0; i < n; i++)
    if (!(busy[i] = fork ()))
      {
	alarm (seconds + 15);
	for (;;)
	  ;
      }
  int bad = 0;
  pid_t pids[4];
  for (int i = 0; i < 4; i++)
    if (!(pids[i] = fork ()))
      {
	struct itimerval it = { { 0, 1000 }, { 0, 1000 } };
	signal (SIGALRM, handler);
	setitimer (ITIMER_REAL, &it, NULL);
	time_t end = time (NULL) + seconds;
	volatile unsigned long x = 0;
	while (time (NULL) < end)
	  for (int j = 0; j < 20000000; j++)
	    x = x * 7 + j;
	_exit (ticks > 0 ? 0 : 9);
      }
  for (int i = 0; i < 4; i++)
    {
      int st;
      waitpid (pids[i], &st, 0);
      if (st)
	{
	  bad++;
	  printf ("BUG: a process that only computes and gets SIGALRM died with status 0x%x\n", st);
	}
    }
  for (int i = 0; i < n; i++)
    kill (busy[i], SIGKILL);
  if (!bad)
    printf ("ok: the 4 computing processes survived (%d busy ones)\n", n);
  return 0;
}
