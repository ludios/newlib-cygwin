/* sigprocmask() with the same pointer for the new and the old mask. */
#include <signal.h>
#include <stdio.h>

int main (void)
{
  sigset_t m, now;
  setvbuf (stdout, NULL, _IONBF, 0);
  sigemptyset (&m);
  sigaddset (&m, SIGUSR1);
  sigprocmask (SIG_SETMASK, &m, &m);
  sigprocmask (SIG_BLOCK, NULL, &now);
  printf ("%s: after sigprocmask (SIG_SETMASK, &m, &m), SIGUSR1 is %s, expected blocked\n",
	  sigismember (&now, SIGUSR1) ? "ok" : "BUG", sigismember (&now, SIGUSR1) ? "blocked" : "not blocked");
  sigemptyset (&m);
  sigaddset (&m, SIGUSR1);
  sigaddset (&m, SIGUSR2);
  sigprocmask (SIG_SETMASK, &m, NULL);
  sigemptyset (&m);
  sigaddset (&m, SIGUSR1);
  sigprocmask (SIG_UNBLOCK, &m, &m);
  sigprocmask (SIG_BLOCK, NULL, &now);
  printf ("%s: after sigprocmask (SIG_UNBLOCK, {SIGUSR1} in m, &m), SIGUSR2 is %s, expected blocked\n",
	  sigismember (&now, SIGUSR2) ? "ok" : "BUG", sigismember (&now, SIGUSR2) ? "blocked" : "not blocked");
  return 0;
}
