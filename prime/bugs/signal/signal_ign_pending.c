/* Ignoring a pending signal discards it. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static volatile int count;
static void handler (int sig) { count++; }

int main (void)
{
  sigset_t set, pending;
  setvbuf (stdout, NULL, _IONBF, 0);
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  sigaddset (&set, SIGURG);
  sigprocmask (SIG_BLOCK, &set, NULL);
  signal (SIGUSR1, handler);
  raise (SIGUSR1);
  signal (SIGUSR1, SIG_IGN);
  signal (SIGUSR1, handler);
  sigpending (&pending);
  printf ("%s: after signal (SIGUSR1, SIG_IGN), SIGUSR1 pending: %d, expected 0\n",
	  sigismember (&pending, SIGUSR1) ? "BUG" : "ok", sigismember (&pending, SIGUSR1));
  struct sigaction sa;
  memset (&sa, 0, sizeof sa);
  sa.sa_handler = handler;
  sigaction (SIGURG, &sa, NULL);
  raise (SIGURG);
  sa.sa_handler = SIG_DFL;
  sigaction (SIGURG, &sa, NULL);
  sigpending (&pending);
  printf ("%s: after sigaction (SIGURG, SIG_DFL), SIGURG pending: %d, expected 0\n",
	  sigismember (&pending, SIGURG) ? "BUG" : "ok", sigismember (&pending, SIGURG));
  return 0;
}
