/* A fault while its signal is blocked or ignored must kill the process. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void fault (int sig)
{
  volatile int *volatile p = (volatile int *) 16;
  *p = 1;
}

static int try (const char *name, int n)
{
  pid_t pid = fork ();
  if (!pid)
    {
      sigset_t all;
      switch (n)
	{
	case 0:
	  sigfillset (&all);
	  sigprocmask (SIG_SETMASK, &all, NULL);
	  break;
	case 1:
	  signal (SIGSEGV, SIG_IGN);
	  break;
	case 2:
	  signal (SIGSEGV, fault);
	  break;
	}
      fault (0);
      _exit (1);
    }
  for (int i = 0; i < 50; i++)
    {
      int st;
      usleep (100000);
      if (waitpid (pid, &st, WNOHANG) == pid)
	{
	  if (WIFSIGNALED (st) && WTERMSIG (st) == SIGSEGV)
	    printf ("ok: %s: killed by SIGSEGV\n", name);
	  else
	    printf ("BUG: %s: status 0x%x, expected SIGSEGV\n", name, st);
	  return 0;
	}
    }
  printf ("BUG: %s: the process still runs 5 s after the fault, expected: killed by SIGSEGV\n", name);
  kill (pid, SIGKILL);
  waitpid (pid, NULL, 0);
  return 1;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("fault with all signals blocked", 0);
  try ("fault with SIGSEGV ignored", 1);
  try ("fault in the SIGSEGV handler", 2);
  return 0;
}
