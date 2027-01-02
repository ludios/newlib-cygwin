/* A fault in a callback of a Cygwin function, in a Cygwin function that gets
   a wrong pointer, or in a signal handler that interrupted a system call, must
   call the handler of SIGSEGV, or end the process with SIGSEGV. */
#include <dirent.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *names[] = { "scandir() callback", "printf (\"%s\", bad pointer)", "signal handler during pause()", 0 };

static void hsegv (int s) { _exit (42); }
static int filter (const struct dirent *d) { *(volatile int *) 16 = 1; return 1; }
static void halrm (int s) { *(volatile int *) 16 = 1; }

static void __attribute__ ((noinline)) crash (int n)
{
  volatile long zero[8];	/* an ordinary local variable */
  struct dirent **list;
  for (int i = 0; i < 8; i++)
    zero[i] = 0;
  switch (n)
    {
    case 0: scandir ("/", &list, filter, NULL); break;
    case 1: printf ("%s", (char *) 16); break;
    case 2: signal (SIGALRM, halrm); alarm (1); pause (); break;
    }
  exit (zero[0] + 1);
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 2)
    {
      if (argv[2][0] == 'h')
	signal (SIGSEGV, hsegv);
      crash (atoi (argv[1]));
    }
  for (int i = 0; names[i]; i++)
    for (int h = 1; h >= 0; h--)
      {
	char n[2] = { '0' + i };
	pid_t pid = fork ();
	int st;
	if (!pid)
	  {
	    execl ("/proc/self/exe", argv[0], n, h ? "h" : "d", NULL);
	    _exit (127);
	  }
	waitpid (pid, &st, 0);
	if (h && st == 42 << 8)
	  printf ("ok: fault in %s: the handler was called\n", names[i]);
	else if (!h && WIFSIGNALED (st) && WTERMSIG (st) == SIGSEGV)
	  printf ("ok: fault in %s: killed by SIGSEGV\n", names[i]);
	else
	  printf ("BUG: fault in %s: wait status 0x%x, expected: %s\n", names[i], st, h ? "the handler of SIGSEGV gets called" : "killed by SIGSEGV");
      }
  return 0;
}
