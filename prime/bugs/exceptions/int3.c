/* A breakpoint instruction must cause SIGTRAP. */
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static void h (int s) { _exit (42); }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      if (argv[1][0] == 'h')
	signal (SIGTRAP, h);
      __asm__ volatile ("int3");
      _exit (1);
    }
  for (int n = 1; n >= 0; n--)
    {
      int st;
      pid_t pid = fork ();
      if (!pid)
	{
	  execl ("/proc/self/exe", argv[0], n ? "h" : "d", NULL);
	  _exit (127);
	}
      waitpid (pid, &st, 0);
      if (n ? st == 42 << 8 : WIFSIGNALED (st) && WTERMSIG (st) == SIGTRAP)
	printf ("ok: %s\n", n ? "the handler was called" : "killed by SIGTRAP");
      else
	printf ("BUG: wait status 0x%x after int3; expected: %s\n", st, n ? "the handler of SIGTRAP gets called" : "killed by SIGTRAP");
    }
  return 0;
}
