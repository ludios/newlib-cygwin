/* A fault in a function that runs on a stack of makecontext() */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>

static char stack[256 * 1024] __attribute__ ((aligned (16)));
static void hsegv (int s) { _exit (42); }
static void fault (void)
{
  *(volatile int *) 16 = 1;
  _exit (1);
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      ucontext_t c, back;
      if (argv[1][0] == 'h')
	signal (SIGSEGV, hsegv);
      getcontext (&c);
      c.uc_stack.ss_sp = stack;
      c.uc_stack.ss_size = sizeof stack;
      c.uc_link = &back;
      makecontext (&c, fault, 0);
      swapcontext (&back, &c);
      _exit (2);
    }
  for (int h = 1; h >= 0; h--)
    {
      int st;
      pid_t pid = fork ();
      if (!pid)
	{
	  execl ("/proc/self/exe", argv[0], h ? "h" : "d", NULL);
	  _exit (127);
	}
      waitpid (pid, &st, 0);
      if (h ? st == 42 << 8 : WIFSIGNALED (st) && WTERMSIG (st) == SIGSEGV)
	printf ("ok: %s\n", h ? "the handler was called" : "killed by SIGSEGV");
      else
	printf ("BUG: wait status 0x%x after a fault on a makecontext() stack; expected: %s\n", st, h ? "the handler of SIGSEGV gets called" : "killed by SIGSEGV");
    }
  return 0;
}
