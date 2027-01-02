/* signals.c: blocked and pending signals, sigwait(), and signals during fork()

   winsup/testsuite has tests of signals that interrupt code outside of the DLL,
   in singlestep-*.c and signal-fork-handler.c.  */

#include "test.h"
#include <malloc.h>
#include <sys/mman.h>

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

/* Blocked signals */

/* The signals that two handlers got, in that order, and their values */
static volatile int arrived[8], values[8], arrived_count;

static void
remember_signal (int signal, siginfo_t *info, void *context UNUSED)
{
  arrived[arrived_count] = signal;
  values[arrived_count++] = info->si_value.sival_int;
}

/* Let a handler with SA_SIGINFO remember the signal.  It isn't interrupted by
   the other ones. */
static void
handle_with_info (int signal)
{
  struct sigaction action = { .sa_sigaction = remember_signal,
			      .sa_flags = SA_SIGINFO };
  sigfillset (&action.sa_mask);
  CHECK (sigaction (signal, &action, NULL) == 0);
}

FIX (blocked_first, 10, "a blocked signal doesn't hold back other signals")
{
  int pairs[][2] = { { SIGUSR1, SIGUSR2 }, { SIGRTMIN, SIGRTMIN + 1 },
		     { SIGRTMIN, SIGTERM }, { SIGUSR1, SIGRTMIN } };
  for (int i = 0; i < 4; i++)
    {
      sigset_t set = set_of (pairs[i][0], pairs[i][0]);
      handle_with_info (pairs[i][0]);
      handle_signal (pairs[i][1], count_signal, 0);
      CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
      signals = arrived_count = 0;
      CHECK (kill (getpid (), pairs[i][0]) == 0);
      CHECK (kill (getpid (), pairs[i][1]) == 0);
      CHECK (signals == 1 && arrived_count == 0);
      CHECK (sigprocmask (SIG_UNBLOCK, &set, NULL) == 0);
      CHECK (signals == 1 && arrived_count == 1);
    }
}

/* Send four signals to this process, which has blocked them. */
static void
send_four (void)
{
  CHECK (sigqueue (getpid (), SIGRTMIN + 1, (union sigval) { 1 }) == 0);
  CHECK (sigqueue (getpid (), SIGRTMIN, (union sigval) { 2 }) == 0);
  CHECK (sigqueue (getpid (), SIGRTMIN + 1, (union sigval) { 3 }) == 0);
  CHECK (sigqueue (getpid (), SIGRTMIN, (union sigval) { 4 }) == 0);
}

/* Cygwin looks at the queue all the time if a signal is in it, so sometimes
   the signals get unblocked just then. */
TEST (order, 20, "pending signals arrive in order when they are unblocked")
{
  static const int expected[] = { 2, 4, 1, 3 };
  sigset_t set = set_of (SIGRTMIN, SIGRTMIN + 1);
  sigset_t other = set_of (SIGUSR1, SIGUSR1);
  siginfo_t info;
  handle_with_info (SIGRTMIN);
  handle_with_info (SIGRTMIN + 1);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  CHECK (sigprocmask (SIG_BLOCK, &other, NULL) == 0);
  CHECK (kill (getpid (), SIGUSR1) == 0);
  for (double end = now () + 1000; now () < end; )
    {
      send_four ();
      for (int i = 0; i < 4; i++)
	{
	  CHECK (sigwaitinfo (&set, &info) == SIGRTMIN + i / 2);
	  CHECK (info.si_value.sival_int == expected[i]);
	}
      send_four ();
      arrived_count = 0;
      CHECK (sigprocmask (SIG_UNBLOCK, &set, NULL) == 0);
      while (arrived_count < 4)
	{
	}
      CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
      for (int i = 0; i < 4; i++)
	{
	  CHECK (arrived[i] == SIGRTMIN + i / 2);
	  CHECK (values[i] == expected[i]);
	}
    }
}

static void *
unblock_and_count (void *arg UNUSED)
{
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  CHECK (pthread_sigmask (SIG_UNBLOCK, &set, NULL) == 0);
  CHECK (pthread_kill (pthread_self (), SIGUSR1) == 0);
  while (signals < 1)
    {
      sleep_ms (1);
    }
  return NULL;
}

FIX (pending_elsewhere, 10, "a thread gets a signal that another one has blocked")
{
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  handle_signal (SIGUSR1, count_signal, 0);
  CHECK (pthread_sigmask (SIG_BLOCK, &set, NULL) == 0);
  CHECK (pthread_kill (pthread_self (), SIGUSR1) == 0);
  CHECK (is_pending (SIGUSR1) && signals == 0);
  pthread_t thread = start_thread (unblock_and_count, NULL);
  CHECK (ends (thread, 5000) && signals == 1 && is_pending (SIGUSR1));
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

/* Catch SIGTSTP, and write to the descriptor all the time. */
static void
write_forever (void *fd)
{
  static const char data[4096];
  leave_group ();
  handle_signal (SIGTSTP, count_signal, SA_RESTART);
  for (;;)
    {
      CHECK (write (*(int *) fd, data, sizeof data) == sizeof data);
    }
}

TEST (cont_before_stop, 20, "SIGCONT works if SIGTSTP comes at the same time")
{
  int fds[2];
  char buffer[65536];
  CHECK (pipe (fds) == 0);
  pid_t pid = start_child (write_forever, &fds[1]);
  CHECK (read (fds[0], buffer, 1) == 1);
  for (int i = 0; i < 200; i++)
    {
      CHECK (kill (pid, SIGSTOP) == 0);
      spin_ms (rand () % 100 / 1e3);
      CHECK (kill (pid, SIGCONT) == 0);
      CHECK (kill (pid, SIGTSTP) == 0);
      /* Read what it has written before. */
      for (int length = 0; length < 200000; )
	{
	  CHECK (readable (fds[0], 5000));
	  length += read (fds[0], buffer, sizeof buffer);
	}
    }
  CHECK (can_be_killed (pid));
}

#ifdef __CYGWIN__
TEST (timer_cont, 10, "a timer goes on after a stop signal discards its SIGCONT")
{
  sigset_t set = set_of (SIGCONT, SIGCONT);
  struct sigevent event = { .sigev_notify = SIGEV_SIGNAL,
			    .sigev_signo = SIGCONT };
  struct itimerspec time = { milliseconds (20), milliseconds (20) };
  struct timespec timeout = milliseconds (2000);
  timer_t timer;
  CHECK (signal (SIGTSTP, SIG_IGN) != SIG_ERR);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  CHECK (timer_create (CLOCK_MONOTONIC, &event, &timer) == 0);
  CHECK (timer_settime (timer, 0, &time, NULL) == 0);
  for (int i = 0; i < 20; i++)
    {
      sleep_ms (40);
      CHECK (kill (getpid (), SIGTSTP) == 0);
      CHECK (sigtimedwait (&set, NULL, &timeout) == SIGCONT);
    }
}
#endif

/* ---- Timers ---- */

static timer_t
start_timer (struct sigevent event, int ms)
{
  struct itimerspec time = { milliseconds (ms), milliseconds (ms) };
  timer_t timer;
  CHECK (timer_create (CLOCK_MONOTONIC, &event, &timer) == 0);
  CHECK (timer_settime (timer, 0, &time, NULL) == 0);
  return timer;
}

/* Check that the timer goes on. */
static void
check_timer (void)
{
  int before = signals;
  for (double end = now () + 5000; signals < before + 5;)
    {
      CHECK (now () < end);
      sleep_ms (10);
    }
}

FIX (lost_signal_of_timer, 20, "a timer goes on if one of its signals is lost")
{
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  handle_signal (SIGUSR1, count_signal, 0);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  CHECK (kill (getpid (), SIGUSR1) == 0);
  start_timer ((struct sigevent) { .sigev_signo = SIGUSR1 }, 20);
  sleep_ms (100);
  CHECK (sigprocmask (SIG_UNBLOCK, &set, NULL) == 0);
  check_timer ();

  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  while (!is_pending (SIGUSR1))
    {
      sleep_ms (1);
    }
  handle_signal (SIGUSR1, SIG_IGN, 0);
  handle_signal (SIGUSR1, count_signal, 0);
  CHECK (sigprocmask (SIG_UNBLOCK, &set, NULL) == 0);
  check_timer ();
}

FIX (signal_of_deleted_timer, 20, "a signal can come after timer_delete()")
{
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  handle_signal (SIGUSR1, count_signal, 0);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  timer_t timer = start_timer ((struct sigevent) { .sigev_signo = SIGUSR1 },
			       10);
  while (!is_pending (SIGUSR1))
    {
      sleep_ms (1);
    }
  CHECK (timer_delete (timer) == 0);
#ifdef __CYGWIN__
  /* Use the memory of the timer for something else. */
  enum { BLOCKS = 1000, SIZE = 144 };
  static unsigned char *blocks[BLOCKS];
  for (int i = 0; i < BLOCKS; i++)
    {
      blocks[i] = HeapAlloc (GetProcessHeap (), 0, SIZE);
      memset (blocks[i], 0xff, SIZE);
    }
#endif
  CHECK (sigprocmask (SIG_UNBLOCK, &set, NULL) == 0);
  CHECK (signals <= 1);	/* Linux discards it. */
#ifdef __CYGWIN__
  for (int i = 0; i < BLOCKS * SIZE; i++)
    {
      CHECK (blocks[i / SIZE][i % SIZE] == 0xff);
    }
#endif
}

static void
count_call (union sigval value)
{
  CHECK (value.sival_int == 7);
  signals++;
}

/* If $MODE is "timer", start a timer, and then this program again, which the
   signal would end. */
static void __attribute__ ((constructor))
be_program (void)
{
  const char *mode = getenv ("MODE");
  if (mode && !strcmp (mode, "timer"))
    {
      struct sigevent event = { .sigev_notify = SIGEV_SIGNAL,
				.sigev_signo = SIGUSR1 };
      start_timer (event, 300);
      CHECK (setenv ("MODE", "wait", 1) == 0);
      execl ("/proc/self/exe", "test", NULL);
      _exit (127);
    }
  if (mode)
    {
      sleep_ms (1000);
      _exit (0);
    }
}

FIX (timer_after_exec, 20, "exec() deletes the timers of timer_create()")
{
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (setenv ("MODE", "timer", 1) == 0);
#ifdef __CYGWIN__
      /* If a Windows program starts it, the old process goes on after exec. */
      char path[PATH_MAX], program[PATH_MAX];
      CHECK (realpath ("/proc/self/exe", path));
      CHECK (cygwin_conv_path (CCP_POSIX_TO_WIN_A, path, program,
			       sizeof program) == 0);
      execl (getenv ("COMSPEC"), "cmd.exe", "/c", program, NULL);
#else
      execl ("/proc/self/exe", "test", NULL);
#endif
      _exit (127);
    }
  CHECK (succeeds (pid));
}

FIX (timer_attributes, 20,
     "timer_create() copies the attributes of the threads")
{
  pthread_attr_t attributes;
  struct sigevent event = { .sigev_notify = SIGEV_THREAD,
			    .sigev_value.sival_int = 7 };
  event.sigev_notify_function = count_call;
  event.sigev_notify_attributes = &attributes;
  CHECK (pthread_attr_init (&attributes) == 0);
  timer_t timer = start_timer (event, 20);
  CHECK (pthread_attr_destroy (&attributes) == 0);
  check_timer ();
  CHECK (timer_delete (timer) == 0);
}

FIX (new_timer, 20, "timer_gettime() returns 0 if nobody has set the timer")
{
  enum { TIMERS = 100 };
  const struct itimerspec zero = { }, later = { { 1000, 0 }, { 1000, 0 } };
  struct itimerspec time;
  timer_t timers[TIMERS];
  /* The second time, they get the memory of the first ones. */
  for (int round = 0; round < 2; round++)
    {
      for (int i = 0; i < TIMERS; i++)
	{
	  CHECK (timer_create (CLOCK_MONOTONIC, NULL, &timers[i]) == 0);
	  CHECK (timer_gettime (timers[i], &time) == 0);
	  CHECK (memcmp (&time, &zero, sizeof time) == 0);
	  CHECK (timer_settime (timers[i], 0, &later, &time) == 0);
	  CHECK (memcmp (&time, &zero, sizeof time) == 0);
	}
      for (int i = 0; i < TIMERS; i++)
	{
	  CHECK (timer_delete (timers[i]) == 0);
	}
    }
}

#ifdef __CYGWIN__		/* glibc has no other mallinfo() anymore. */
FIX (timer_memory, 30, "the threads of a timer don't leak memory")
{
  struct sigevent event = { .sigev_notify = SIGEV_THREAD,
			    .sigev_value.sival_int = 7 };
  event.sigev_notify_function = count_call;
  start_timer (event, 2);
  int before = 0;
  for (int calls = 100; calls <= 600; calls += 500)
    {
      while (signals < calls)
	{
	  sleep_ms (1);
	}
      int used = mallinfo ().uordblks;
      CHECK (before == 0 || used - before < 10000);
      before = used;
    }
}
#endif

FIX (start_timer_often, 30,
     "timer_settime() doesn't hang if the signal is ignored")
{
  struct sigevent event = { .sigev_signo = SIGUSR1 };
  struct itimerspec past = { .it_value.tv_sec = 1 };
  timer_t timer;
  handle_signal (SIGUSR1, SIG_IGN, 0);
  CHECK (timer_create (CLOCK_REALTIME, &event, &timer) == 0);
  for (int i = 0; i < 20000; i++)
    {
      CHECK (timer_settime (timer, TIMER_ABSTIME, &past, NULL) == 0);
      spin_ms (rand () % 20 / 1000.0);
    }
}

FIX (delete_starting_timer, 30, "timer_delete() works while a thread starts")
{
  struct sigevent event = { .sigev_notify = SIGEV_THREAD,
			    .sigev_value.sival_int = 7 };
  struct itimerspec past = { .it_value.tv_sec = 1 };
  event.sigev_notify_function = count_call;
  for (int i = 0; i < 3000; i++)
    {
      timer_t timer;
      CHECK (timer_create (CLOCK_REALTIME, &event, &timer) == 0);
      CHECK (timer_settime (timer, TIMER_ABSTIME, &past, NULL) == 0);
      spin_ms (rand () % 100 / 1000.0);
      CHECK (timer_delete (timer) == 0);
    }
}

/* What the threads of the following test have done, in shared memory */
enum { COMPUTED, CREATED, SENT, OPENED, READ, KINDS };
static volatile int *work;

static void *
compute (void *arg UNUSED)
{
  for (;;)
    {
      work[COMPUTED]++;
    }
  return NULL;
}

static void *
do_nothing (void *arg)
{
  return arg;
}

static void *
create_threads (void *arg UNUSED)
{
  for (;;)
    {
      CHECK (pthread_join (start_thread (do_nothing, NULL), NULL) == 0);
      work[CREATED]++;
    }
}

static void *
send_signals (void *arg UNUSED)
{
  for (;;)
    {
      CHECK (kill (getpid (), SIGUSR1) == 0);
      work[SENT]++;
    }
}

static void *
open_files (void *arg UNUSED)
{
  for (;;)
    {
      FILE *f = fopen ("/dev/null", "w");
      CHECK (f && fclose (f) == 0);
      work[OPENED]++;
    }
}

static void *
read_bytes (void *fd)
{
  for (;;)
    {
      char c;
      CHECK (read (*(int *) fd, &c, 1) == 1);
      work[READ]++;
    }
}

static void
run_threads (void *fd)
{
  /* If this process hangs, kill() for its group hangs, too. */
  leave_group ();
  signal (SIGUSR1, SIG_IGN);
  start_thread (compute, NULL);
  start_thread (create_threads, NULL);
  start_thread (send_signals, NULL);
  start_thread (open_files, NULL);
  start_thread (read_bytes, fd);
  for (;;)
    {
      pause ();
    }
}

/* Return how many kinds of threads do something within ms milliseconds. */
static int
count_working (int ms)
{
  int before[KINDS], working = 0;
  memcpy (before, (int *) work, sizeof before);
  sleep_ms (ms);
  for (int i = 0; i < KINDS; i++)
    {
      working += work[i] != before[i];
    }
  return working;
}

RARE (stop_threads, 30, "SIGSTOP and SIGCONT work with busy threads")
{
  int fds[2], status;
  CHECK (pipe (fds) == 0);
  work = mmap (NULL, KINDS * sizeof *work, PROT_READ | PROT_WRITE,
	       MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  CHECK (work != MAP_FAILED);
  pid_t pid = start_child (run_threads, &fds[0]);
  for (int i = 0; i < 20; i++)
    {
      /* Wait until all threads go on. */
      while (count_working (1) < KINDS)
	{
	  CHECK (readable (fds[0], 0) || write (fds[1], "x", 1) == 1);
	}
      sleep_ms (i % 10);
      CHECK (kill (pid, SIGSTOP) == 0);
      CHECK (waitpid (pid, &status, WUNTRACED) == pid && WIFSTOPPED (status));
      /* A system call that has begun can end first. */
      while (count_working (5) > 0)
	{
	}
      CHECK (write (fds[1], "x", 1) == 1);
      CHECK (count_working (20) == 0);
      CHECK (kill (pid, i < 19 ? SIGCONT : SIGKILL) == 0);
    }
  CHECK (waitpid (pid, &status, 0) == pid);
  CHECK (WIFSIGNALED (status) && WTERMSIG (status) == SIGKILL);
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

FIX (sigwaitinfo_bad_pointer, 10, "sigwaitinfo() fails with a bad pointer")
{
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  handle_signal (SIGUSR2, count_signal, 0);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  CHECK (kill (getpid (), SIGUSR1) == 0);
  CHECK (sigwaitinfo (&set, invalid) == -1 && errno == EFAULT);
  /* Signals still work. */
  CHECK (kill (getpid (), SIGUSR2) == 0 && signals == 1);
}

static void
change_errno (int signal UNUSED)
{
  signals++;
  errno = ECHILD;
}

FIX (sigwaitinfo_errno, 10, "sigwaitinfo() fails with EINTR whatever a handler does")
{
  sigset_t set = set_of (SIGUSR1, SIGUSR1);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  set_alarm (change_errno, 0, 100, 100);
  CHECK (sigwaitinfo (&set, NULL) == -1 && errno == EINTR && signals > 0);
  stop_alarm ();
}

/* Wait until another signal has interrupted this handler. */
static void
wait_for_other (int signal UNUSED)
{
  for (double end = now () + 5000; signals == 0 && now () < end; )
    {
    }
}

static void
send_both (void *arg UNUSED)
{
  sleep_ms (200);
  CHECK (kill (getppid (), SIGUSR1) == 0);
  sleep_ms (200);
  CHECK (kill (getppid (), SIGUSR2) == 0);
}

TEST (nested_in_read, 20, "a signal interrupts a handler that interrupted read()")
{
  int fds[2];
  char c;
  CHECK (pipe (fds) == 0);
  handle_signal (SIGUSR1, wait_for_other, 0);
  handle_signal (SIGUSR2, count_signal, 0);
  start_child (send_both, NULL);
  CHECK (read (fds[0], &c, 1) == -1 && errno == EINTR && signals == 1);
  CHECK (write (fds[1], "x", 1) == 1 && read (fds[0], &c, 1) == 1);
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

RARE (signal_during_fork, 30, "A signal during fork() isn't blocked in a child")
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
