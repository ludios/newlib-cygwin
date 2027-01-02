/* sigaction() must return sa_mask and sa_flags as they were set. */
#include <signal.h>
#include <stdio.h>
#include <string.h>

static int depth, max, calls;
static void handler (int sig) { if (++depth > max) max = depth; if (++calls < 2) raise (sig); depth--; }

int main (void)
{
  struct sigaction sa, old;
  setvbuf (stdout, NULL, _IONBF, 0);
  memset (&sa, 0, sizeof sa);
  sa.sa_handler = handler;
  sigemptyset (&sa.sa_mask);
  sigaction (SIGUSR1, &sa, NULL);
  siginterrupt (SIGUSR1, 1);
  sigaction (SIGUSR1, NULL, &old);
  printf ("old.sa_flags after siginterrupt (SIGUSR1, 1) is 0x%x\n", old.sa_flags);
  printf ("%s: old.sa_mask contains SIGUSR1: %d, expected 0\n", sigismember (&old.sa_mask, SIGUSR1) ? "BUG" : "ok", sigismember (&old.sa_mask, SIGUSR1));
  old.sa_flags = SA_NODEFER;		/* change only the flags */
  sigaction (SIGUSR1, &old, NULL);
  raise (SIGUSR1);
  printf ("%s: after adding SA_NODEFER to it, the handler was called %d levels deep, expected 2\n", max == 2 ? "ok" : "BUG", max);
  return 0;
}
