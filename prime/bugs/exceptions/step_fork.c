/* A handler that interrupts computing code calls fork(), and the child returns
   from the handler. */
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int done;
static volatile pid_t child = -1;
static void handler (int sig)
{
  child = fork ();
  done = 1;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct itimerval it = { { 0, 0 }, { 0, 100000 } };
  signal (SIGALRM, handler);
  setitimer (ITIMER_REAL, &it, NULL);
  while (!done)
    ;
  if (child == 0)
    _exit (5);
  int st = 0;
  waitpid (child, &st, 0);
  if (WIFEXITED (st) && WEXITSTATUS (st) == 5)
    printf ("ok: the child returned from the handler\n");
  else
    printf ("BUG: the child died when it returned from the handler, status 0x%x; expected exit code 5\n", st);
  return 0;
}
