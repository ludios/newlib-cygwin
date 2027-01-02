/* Faults that a SIGSEGV handler repairs, and timer signals at the same time. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static char *page;
static volatile int ticks;
static volatile long faults;
static void segv (int sig, siginfo_t *si, void *ctx)
{
  faults++;
  mprotect (page, 65536, PROT_READ | PROT_WRITE);
}
static void handler (int sig) { ticks++; }

int main (int argc, char **argv)
{
  int seconds = argc > 1 ? atoi (argv[1]) : 15;
  setvbuf (stdout, NULL, _IONBF, 0);
  int bad = 0;
  pid_t pids[4];
  for (int i = 0; i < 4; i++)
    if (!(pids[i] = fork ()))
      {
	page = mmap (NULL, 65536, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	struct sigaction sa = { .sa_sigaction = segv, .sa_flags = SA_SIGINFO };
	sigaction (SIGSEGV, &sa, NULL);
	struct itimerval it = { { 0, 1000 }, { 0, 1000 } };
	signal (SIGALRM, handler);
	setitimer (ITIMER_REAL, &it, NULL);
	time_t end = time (NULL) + seconds;
	while (time (NULL) < end)
	  {
	    mprotect (page, 65536, PROT_NONE);
	    *(volatile char *) page = 1;
	  }
	printf ("%ld faults, %d ticks\n", faults, ticks);
	_exit (0);
      }
  for (int i = 0; i < 4; i++)
    {
      int st;
      waitpid (pids[i], &st, 0);
      if (st)
	{
	  bad++;
	  printf ("BUG: a process died with status 0x%x\n", st);
	}
    }
  if (!bad)
    printf ("ok: all 4 processes survived\n");
  return 0;
}
