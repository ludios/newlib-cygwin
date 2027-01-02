/* signals.c: blocked and pending signals, sigwait(), and signals during fork()

   winsup/testsuite has tests of signals that interrupt code outside of the DLL,
   in singlestep-*.c and signal-fork-handler.c.  */

#include "test.h"

static sigset_t
set_of (int signal, int signal2)
{
  sigset_t set;
  sigemptyset (&set);
  sigaddset (&set, signal);
  sigaddset (&set, signal2);
  return set;
}

static bool
is_pending (int signal)
{
  sigset_t set;
  CHECK (sigpending (&set) == 0);
  return sigismember (&set, signal);
}

/* SIGTSTP only stops a process whose parent is in the same session, but in
   another process group. */
static void
leave_group (void)
{
  CHECK (setpgid (0, 0) == 0);
}

/* Stop signals and SIGCONT */

/* Send two signals to this process, which has blocked the first one, and
   unblock that.  If the process was not stopped, or goes on, write to fd. */
struct two_signals
{
  int first, second, fd;
};

static void
send_two (void *arg)
{
  struct two_signals *s = arg;
  sigset_t set = set_of (s->first, s->first);
  leave_group ();
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  CHECK (kill (getpid (), s->first) == 0 && is_pending (s->first));
  CHECK (kill (getpid (), s->second) == 0);
  CHECK (sigprocmask (SIG_UNBLOCK, &set, NULL) == 0);
  CHECK (write (s->fd, "x", 1) == 1);
}

FIX (cont_discards_stop, 10, "SIGCONT discards a pending SIGTSTP")
{
  int fds[2], status;
  CHECK (pipe (fds) == 0);
  struct two_signals s = { SIGTSTP, SIGCONT, fds[1] };
  pid_t pid = start_child (send_two, &s);
  CHECK (waitpid (pid, &status, WUNTRACED) == pid);
  CHECK (WIFEXITED (status) && WEXITSTATUS (status) == 0);
}

TEST (stop_discards_cont, 10, "SIGSTOP discards a pending SIGCONT")
{
  int fds[2], status;
  CHECK (pipe (fds) == 0);
  struct two_signals s = { SIGCONT, SIGSTOP, fds[1] };
  pid_t pid = start_child (send_two, &s);
  CHECK (waitpid (pid, &status, WUNTRACED) == pid && WIFSTOPPED (status));
  CHECK (!readable (fds[0], 200));
  CHECK (kill (pid, SIGCONT) == 0 && succeeds (pid));
}

/* sigwait() etc. */

static void
wait_for_usr1 (void *handled)
{
  int signal;
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  leave_group ();
  handle_signal (SIGUSR2, count_signal, 0);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  CHECK (sigwait (&set, &signal) == 0 && signal == SIGUSR1);
  CHECK (signals == *(int *) handled);
}

FIX (sigwait_others, 20, "sigwait() handles other signals and goes on waiting")
{
  int status, handled = 2;
  pid_t pid = start_child (wait_for_usr1, &handled);
  for (int i = 0; i < 2; i++)
    {
      sleep_ms (200);
      CHECK (kill (pid, SIGUSR2) == 0);
      sleep_ms (200);
      CHECK (kill (pid, SIGTSTP) == 0);
      CHECK (waitpid (pid, &status, WUNTRACED) == pid && WIFSTOPPED (status));
      CHECK (kill (pid, SIGCONT) == 0);
    }
  sleep_ms (200);
  CHECK (kill (pid, SIGUSR1) == 0 && succeeds (pid));

  for (int i = 0; i < 2; i++)
    {
      int signal = i ? SIGKILL : SIGTERM;
      pid = start_child (wait_for_usr1, &handled);
      sleep_ms (200);
      CHECK (kill (pid, signal) == 0 && waitpid (pid, &status, 0) == pid);
      CHECK (WIFSIGNALED (status) && WTERMSIG (status) == signal);
    }
}

/* Wait for all signals, and write each to the descriptor. */
static void
wait_for_all (void *fd)
{
  int signal;
  sigset_t set;
  sigfillset (&set);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  for (;;)
    {
      CHECK (sigwait (&set, &signal) == 0);
      CHECK (write (*(int *) fd, &signal, sizeof signal) == sizeof signal);
    }
}

FIX (sigwait_kill, 20, "sigwait() can't wait for SIGKILL and SIGSTOP")
{
  int fds[2], status, signal;
  CHECK (pipe (fds) == 0);
  pid_t pid = start_child (wait_for_all, &fds[1]);
  sleep_ms (200);
  CHECK (kill (pid, SIGTERM) == 0);
  CHECK (read (fds[0], &signal, sizeof signal) == sizeof signal);
  CHECK (signal == SIGTERM);
  CHECK (kill (pid, SIGSTOP) == 0);
  CHECK (waitpid (pid, &status, WUNTRACED) == pid && WIFSTOPPED (status));
  CHECK (kill (pid, SIGCONT) == 0);
  CHECK (read (fds[0], &signal, sizeof signal) == sizeof signal);
  CHECK (signal == SIGCONT);
  CHECK (kill (pid, SIGKILL) == 0 && waitpid (pid, &status, 0) == pid);
  CHECK (WIFSIGNALED (status) && WTERMSIG (status) == SIGKILL);
}

FIX (sigtimedwait_nothing, 10, "sigtimedwait() times out with an empty set")
{
  sigset_t set = set_of (SIGKILL, SIGSTOP);
  struct timespec timeout = milliseconds (50);
  CHECK (sigtimedwait (&set, NULL, &timeout) == -1 && errno == EAGAIN);
  sigemptyset (&set);
  CHECK (sigtimedwait (&set, NULL, &timeout) == -1 && errno == EAGAIN);
}

FIX (sigwaitinfo_ends, 10, "A signal stays blocked after sigwaitinfo() failed")
{
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  set_alarm (count_signal, 0, 100, 100);
  CHECK (sigwaitinfo (&set, NULL) == -1 && errno == EINTR && signals > 0);
  stop_alarm ();
  CHECK (kill (getpid (), SIGUSR1) == 0 && is_pending (SIGUSR1));
  CHECK (sigwaitinfo (&set, NULL) == SIGUSR1);
}

/* Send SIGUSR1 to the parent for 2 seconds. */
static void
send_to_parent (void *arg UNUSED)
{
  for (double end = now () + 2000; now () < end; )
    {
      CHECK (kill (getppid (), SIGUSR1) == 0);
      spin_ms (rand () % 100 / 1e3);
    }
}

/* SIGUSR1 would end this process. */
RARE (sigtimedwait_ends, 20, "A signal stays blocked when sigtimedwait() ends")
{
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  struct timespec zero = {};
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  pid_t pid = start_child (send_to_parent, NULL);
  int status;
  while (waitpid (pid, &status, WNOHANG) == 0)
    {
      for (int i = 0; i < 100; i++)
	{
	  sigtimedwait (&set, NULL, &zero);
	}
    }
  CHECK (WIFEXITED (status) && WEXITSTATUS (status) == 0);
}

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
