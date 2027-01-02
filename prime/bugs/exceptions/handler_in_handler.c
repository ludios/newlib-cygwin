/* A fault in a signal handler, for which the program has a handler, too. */
#include <errno.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static sigjmp_buf inner, outer;
static volatile int calls, recovered;
static void fault (void) { *(volatile int *) 16 = 1; }

/* SIGALRM interrupts read(); its handler probes an address */
static void on_segv (int s) { siglongjmp (inner, 1); }
static void on_alrm (int s)
{
  if (!sigsetjmp (inner, 1))
    fault ();
  else
    recovered = 1;
}

/* The handler of a SIGSEGV causes another one (SA_NODEFER) */
static void on_segv2 (int s)
{
  if (++calls == 2)
    siglongjmp (inner, 1);
  if (!sigsetjmp (inner, 1))
    fault ();
  else
    recovered = 1;
  siglongjmp (outer, 1);
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int n = 0; n < 2; n++)
    {
      const char *name = n ? "fault in the handler of another fault"
			   : "fault in a handler that interrupted read()";
      int st;
      pid_t pid = fork ();
      if (!pid)
	{
	  struct sigaction sa = { .sa_flags = SA_NODEFER };
	  sa.sa_handler = n ? on_segv2 : on_segv;
	  sigaction (SIGSEGV, &sa, NULL);
	  if (n)
	    {
	      if (!sigsetjmp (outer, 1))
		fault ();
	    }
	  else
	    {
	      int fd[2];
	      char c;
	      struct sigaction al = { .sa_handler = on_alrm };
	      sigaction (SIGALRM, &al, NULL);
	      pipe (fd);
	      alarm (1);
	      read (fd[0], &c, 1);
	    }
	  _exit (recovered ? 42 : 1);
	}
      waitpid (pid, &st, 0);
      if (st == 42 << 8)
	printf ("ok: %s: the program's SIGSEGV handler was called\n", name);
      else
	printf ("BUG: %s: the program died with wait status 0x%x; expected: its SIGSEGV handler gets called\n", name, st);
    }
  return 0;
}
