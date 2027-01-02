/* signals.c: blocked and pending signals, sigwait(), and signals during fork()

   winsup/testsuite has tests of signals that interrupt code outside of the DLL,
   in singlestep-*.c and signal-fork-handler.c.  */

#include "test.h"

/* fork() */

static volatile bool stop;

/* Send SIGUSR1 to a thread about every 0.5 ms. */
static void *
send_to_thread (void *thread)
{
  while (!stop)
    {
      CHECK (pthread_kill (*(pthread_t *) thread, SIGUSR1) == 0);
      spin_ms (0.5);
    }
  return NULL;
}

FIX (signal_during_fork, 30, "A signal during fork() isn't blocked in a child")
{
  pthread_t self = pthread_self ();
  handle_signal (SIGUSR1, count_signal, SA_RESTART);
  pthread_t sender = start_thread (send_to_thread, &self);
  for (int i = 0; i < 20; i++)
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  signals = 0;
	  CHECK (kill (getpid (), SIGUSR1) == 0 && signals == 1);
	  _exit (0);
	}
      CHECK (succeeds (pid));
    }
  stop = true;
  CHECK (ends (sender, 5000));
}
