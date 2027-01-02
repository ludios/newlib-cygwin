/* sigpending() with real-time signals */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <poll.h>
#include <sys/signalfd.h>

static void h (int s) {}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sigset_t s, p;
  sigemptyset (&s);
  for (int i = SIGRTMIN; i <= SIGRTMAX; i++) sigaddset (&s, i);
  sigprocmask (SIG_BLOCK, &s, NULL);
  int fd = signalfd (-1, &s, 0);
  int sig = SIGRTMIN + 5;
  signal (sig, h); signal (SIGRTMIN, h);
  kill (getpid (), sig);
  int r = sigpending (&p);
  struct pollfd pf = { fd, POLLIN };
  int pr = poll (&pf, 1, 1000);
  printf ("%s: SIGRTMIN+5 is pending: sigpending() returns %d, says %d (expected 1), set %lx; poll() of the signalfd returns %d (expected 1)\n",
	  sigismember (&p, sig) == 1 && pr == 1 ? "ok" : "BUG", r, sigismember (&p, sig), *(unsigned long *) &p, pr);
  kill (getpid (), SIGRTMIN);
  sigpending (&p);
  printf ("%s: SIGRTMIN is pending, too: SIGRTMIN+9, which nobody sent, is pending: %d (expected 0), set %lx\n",
	  sigismember (&p, SIGRTMIN + 9) ? "BUG" : "ok", sigismember (&p, SIGRTMIN + 9), *(unsigned long *) &p);
  return 0;
}
