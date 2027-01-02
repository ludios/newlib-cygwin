/* A handler called from sigsuspend() runs with the mask of sigsuspend() plus sa_mask. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static sigset_t in_handler;
static volatile int nested;
static void handler2 (int sig) { nested++; }
static void handler (int sig)
{
  sigprocmask (SIG_BLOCK, NULL, &in_handler);
  kill (getpid (), SIGUSR2);		/* sigsuspend() has unblocked it */
  printf ("%s: SIGUSR2 is %s in a handler called from sigsuspend (empty set), its handler was called %d times there, expected 1\n",
	  nested ? "ok" : "BUG", sigismember (&in_handler, SIGUSR2) ? "blocked" : "not blocked", nested);
}

int main (void)
{
  sigset_t block, empty;
  setvbuf (stdout, NULL, _IONBF, 0);
  sigemptyset (&empty);
  sigemptyset (&block);
  sigaddset (&block, SIGUSR1);
  sigaddset (&block, SIGUSR2);
  sigprocmask (SIG_BLOCK, &block, NULL);
  signal (SIGUSR1, handler);
  signal (SIGUSR2, handler2);
  kill (getpid (), SIGUSR1);
  sigsuspend (&empty);

  /* The other way around: sigsuspend() blocks SIGUSR2, which was unblocked. */
  return 0;
}
