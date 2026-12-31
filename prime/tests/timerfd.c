/* timerfd.c: Do timers with a descriptor work, also in other threads and
   processes? */

#include "test.h"
#include <sys/ioctl.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>

/* Let a timer go off after some milliseconds, and then regularly unless
   interval is 0. */
static void
set_timer (int fd, double first, double interval)
{
  struct itimerspec times = { milliseconds (interval), milliseconds (first) };
  CHECK (timerfd_settime (fd, 0, &times, NULL) == 0);
}

static int
new_timer (int flags, double first, double interval)
{
  int fd = timerfd_create (CLOCK_MONOTONIC, flags);
  CHECK (fd >= 0);
  set_timer (fd, first, interval);
  return fd;
}

/* Read how often the timer has gone off since the last time.  Wait until it has
   at least once. */
static int
read_count (int fd)
{
  uint64_t count;
  CHECK (read (fd, &count, sizeof count) == sizeof count);
  CHECK (count > 0);
  return count;
}

/* Return whether at least ms milliseconds have gone by.  Windows counts time in
   ticks of 15.6 ms, so that its timers can go off a bit early, above all in
   a virtual machine that is busy. */
static bool
took (double begin, double ms)
{
  return now () - begin > ms * 0.7;
}

/* Return how long it is until the timer goes off, in milliseconds. */
static double
remaining (int fd)
{
  struct itimerspec times;
  CHECK (timerfd_gettime (fd, &times) == 0);
  return times.it_value.tv_sec * 1e3 + times.it_value.tv_nsec / 1e6;
}

TEST (once, 30, "A timer goes off once, and not at once")
{
  double begin = now ();
  int fd = new_timer (0, 500, 0);
  double left = remaining (fd);
  CHECK (left > 0 && left <= 500);
  CHECK (read_count (fd) == 1);
  CHECK (took (begin, 500));
  CHECK (remaining (fd) == 0);
  CHECK (!readable (fd, 100));
}

TEST (regularly, 30, "read() tells how often a timer has gone off")
{
  enum { INTERVAL = 20 };
  double begin = now ();
  int fd = new_timer (0, INTERVAL, INTERVAL);
  sleep_ms (15 * INTERVAL);
  int count = read_count (fd);
  CHECK (count >= 10);
  while (count < 30)
    {
      count += read_count (fd);
    }
  CHECK (count <= (now () - begin) / INTERVAL + 5);
}

TEST (absolute, 30, "A timer can go off at a given time, for each clock")
{
  static const clockid_t clocks[] = { CLOCK_MONOTONIC, CLOCK_REALTIME,
				      CLOCK_BOOTTIME };
  for (int i = 0; i < 3; i++)
    {
      struct timespec time;
      struct itimerspec times = { .it_interval = { 0, 0 } };
      int fd = timerfd_create (clocks[i], 0);
      CHECK (fd >= 0 && clock_gettime (clocks[i], &time) == 0);

      double begin = now ();
      times.it_value = milliseconds (time.tv_sec * 1e3
				     + time.tv_nsec / 1e6 + 100);
      CHECK (timerfd_settime (fd, TFD_TIMER_ABSTIME, &times, NULL) == 0);
      CHECK (read_count (fd) == 1);
      CHECK (took (begin, 100));

      /* If it's in the past, all the times since then count. */
      times.it_interval = milliseconds (30);
      CHECK (timerfd_settime (fd, TFD_TIMER_ABSTIME, &times, NULL) == 0);
      sleep_ms (150);
      CHECK (read_count (fd) >= 4);
      CHECK (close (fd) == 0);
    }
}

TEST (changed, 30, "A timer can be changed and stopped")
{
  int fd = new_timer (0, 3600 * 1000, 0);
  struct itimerspec soon = { { 0, 0 }, milliseconds (20) }, old;
  uint64_t count;
  set_nonblocking (fd, true);	/* An official DLL ignores TFD_NONBLOCK. */
  CHECK (timerfd_settime (fd, 0, &soon, &old) == 0);
  CHECK (old.it_value.tv_sec >= 3500 && old.it_value.tv_sec <= 3600);
  CHECK (readable (fd, 20000));
  /* Setting it forgets that it has gone off. */
  set_timer (fd, 3600 * 1000, 0);
  CHECK (!readable (fd, 0));
  CHECK (read (fd, &count, sizeof count) == -1 && errno == EAGAIN);
  set_timer (fd, 300, 20);
  set_timer (fd, 0, 0);
  CHECK (remaining (fd) == 0);
  CHECK (!readable (fd, 400));
}

FIX (stopped, 30, "Stopping a timer forgets that it has gone off")
{
  int fd = new_timer (0, 1, 0);
  CHECK (readable (fd, 20000));
  set_timer (fd, 0, 0);
  CHECK (!readable (fd, 0));
  set_timer (fd, 1, 0);
  CHECK (read_count (fd) == 1);
}

FIX (nonblocking, 30, "TFD_NONBLOCK and SFD_NONBLOCK let read() fail at once")
{
  char buffer[sizeof (struct signalfd_siginfo)];
  sigset_t set;
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  for (int i = 0; i < 2; i++)
    {
      int fd = i ? signalfd (-1, &set, SFD_NONBLOCK | SFD_CLOEXEC)
		 : new_timer (TFD_NONBLOCK | TFD_CLOEXEC, 0, 0);
      CHECK (fcntl (fd, F_GETFL) & O_NONBLOCK);
      CHECK (fcntl (fd, F_GETFD) == FD_CLOEXEC);
      CHECK (read (fd, buffer, sizeof buffer) == -1 && errno == EAGAIN);
    }
}

FIX (signals, 30, "signalfd() reports each signal")
{
  static const int wanted[] = { SIGHUP, SIGILL, SIGTRAP, SIGUSR1, SIGTERM };
  sigset_t set;
  sigemptyset (&set);
  for (int i = 0; i < 5; i++)
    {
      sigaddset (&set, wanted[i]);
    }
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
  int fd = signalfd (-1, &set, 0);
  for (int i = 0; i < 5; i++)
    {
      struct signalfd_siginfo info;
      CHECK (!readable (fd, 0));
      CHECK (kill (getpid (), wanted[i]) == 0);
      CHECK (readable (fd, 10000));
      CHECK (read (fd, &info, sizeof info) == sizeof info);
      CHECK (info.ssi_signo == (unsigned) wanted[i]);
    }
}

static void *
set_later (void *fd)
{
  sleep_ms (100);
  set_timer (*(int *) fd, 1, 0);
  return NULL;
}

TEST (set_meanwhile, 30, "read() and poll() notice that a timer was changed")
{
  int fd = new_timer (0, 3600 * 1000, 0);
  for (int i = 0; i < 2; i++)
    {
      pthread_t thread = start_thread (set_later, &fd);
      CHECK (i || readable (fd, -1));
      CHECK (read_count (fd) == 1);
      CHECK (ends (thread, 20000));
    }
}

TEST (never_writable, 30, "A timer is never ready for writing")
{
  int fd = new_timer (0, 1, 0);
  CHECK (poll_one (fd, POLLIN | POLLOUT | POLLPRI, 20000) == POLLIN);
  CHECK (poll_one (fd, POLLOUT | POLLPRI, 50) == 0);
  CHECK (write (fd, "12345678", 8) == -1 && errno == EINVAL);
}

TEST (invalid, 30, "Invalid arguments give an error")
{
  int fd = new_timer (0, 1, 0);
  struct itimerspec times = { { 0, 0 }, { 0, 1000000000 } };
  char small[7];
  CHECK (timerfd_create (12345, 0) == -1 && errno == EINVAL);
  CHECK (timerfd_create (CLOCK_MONOTONIC, 1) == -1 && errno == EINVAL);
  CHECK (timerfd_settime (fd, 0, &times, NULL) == -1 && errno == EINVAL);
  CHECK (timerfd_settime (fd, 0, invalid, NULL) == -1 && errno == EFAULT);
  CHECK (timerfd_gettime (0, &times) == -1 && errno == EINVAL);
  CHECK (readable (fd, 20000));
  CHECK (read (fd, small, sizeof small) == -1 && errno == EINVAL);
  CHECK (read (fd, invalid, 8) == -1 && errno == EFAULT);
}

static void *
use_timer (void *fd)
{
  set_timer (*(int *) fd, 1, 0);
  read_count (*(int *) fd);
  return NULL;
}

FIX (invalid_old_value, 30, "Others can use a timer after an invalid pointer")
{
  int fd = new_timer (0, 3600 * 1000, 0);
  struct itimerspec times = { { 0, 0 }, milliseconds (3600 * 1000) };
  CHECK (timerfd_gettime (fd, invalid) == -1 && errno == EFAULT);
  CHECK (ends (start_thread (use_timer, &fd), 10000));
  CHECK (timerfd_settime (fd, 0, &times, invalid) == -1 && errno == EFAULT);
  CHECK (ends (start_thread (use_timer, &fd), 10000));
}

static volatile int woken;

static void *
wait_for_timer (void *fd)
{
  read_count (*(int *) fd);
  __sync_fetch_and_add (&woken, 1);
  return NULL;
}

TEST (two_readers, 30, "If two threads read, each expiration wakes up one")
{
  int fd = new_timer (0, 3600 * 1000, 0);
  pthread_t threads[2];
  for (int i = 0; i < 2; i++)
    {
      threads[i] = start_thread (wait_for_timer, &fd);
    }
  for (int i = 0; i < 2; i++)
    {
      sleep_ms (100);
      CHECK (woken == i);
      set_timer (fd, 1, 0);
      while (woken == i)
	{
	  sleep_ms (1);
	}
    }
  for (int i = 0; i < 2; i++)
    {
      CHECK (ends (threads[i], 20000));
    }
}

TEST (duplicate, 30, "A duplicate works after the original was closed")
{
  int fd = new_timer (0, 100, 0), copy = dup (fd);
  CHECK (copy >= 0);
  CHECK (close (fd) == 0);
  CHECK (read_count (copy) == 1);
  set_timer (copy, 1, 0);
  CHECK (readable (copy, 20000));
}

/* Child processes */

static void
use_inherited (void *timer)
{
  int fd = *(int *) timer;
  set_timer (fd, 20, 0);
  CHECK (readable (fd, 20000));
  CHECK (read_count (fd) == 1);
  /* The parent waits for this. */
  set_timer (fd, 20, 0);
  CHECK (close (fd) == 0);
}

FIX (in_child, 30, "A child can use the timers of its parent")
{
  static const int flags[] = { TFD_CLOEXEC, 0 };
  for (int i = 0; i < 2; i++)
    {
      int fd = new_timer (flags[i], 0, 0);
      pid_t pid = start_child (use_inherited, &fd);
      CHECK (succeeds (pid));
      CHECK (readable (fd, 20000));
      CHECK (read_count (fd) == 1);
      set_timer (fd, 1, 0);
      CHECK (read_count (fd) == 1);
    }
}

/* The program that after_exec starts ends here, before main(). */
static void __attribute__ ((constructor))
continue_after_exec (void)
{
  int kept, closed;
  const char *fds = getenv ("TIMERS");
  if (fds)
    {
      CHECK (sscanf (fds, "%d %d", &kept, &closed) == 2);
      CHECK (fcntl (closed, F_GETFD) == -1 && errno == EBADF);
      CHECK (read_count (kept) == 1);
      set_timer (kept, 20, 20);
      CHECK (readable (kept, 20000));
      pid_t pid = start_child (use_inherited, &kept);
      CHECK (succeeds (pid));
      _exit (0);
    }
}

FIX (after_exec, 30, "A new program can use a timer, unless it's close-on-exec")
{
  char fds[30];
  int closed = new_timer (TFD_CLOEXEC, 1, 0), kept = new_timer (0, 100, 0);
  snprintf (fds, sizeof fds, "%d %d", kept, closed);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (setenv ("TIMERS", fds, 1) == 0);
      execl ("/proc/self/exe", "timerfd", NULL);
      CHECK (!"reached");
    }
  CHECK (succeeds (pid));
}

TEST (interrupted, 30, "A signal ends read(), unless it has SA_RESTART")
{
  int fd = new_timer (0, 3600 * 1000, 0);
  uint64_t count;
  set_alarm (count_signal, 0, 50, 50);
  CHECK (read (fd, &count, sizeof count) == -1 && errno == EINTR);
  set_alarm (count_signal, SA_RESTART, 50, 50);
  signals = 0;
  set_timer (fd, 300, 0);
  CHECK (read_count (fd) == 1);
  CHECK (signals > 0);
}

static int timer;
static bool closing;		/* Whether the child closes the timer */
static volatile pid_t child;

static void
fork_in_handler (int sig UNUSED)
{
  child = fork ();
  CHECK (child >= 0);
  if (child == 0 && closing)
    {
      CHECK (close (timer) == 0);
    }
}

FIX (forked_in_read, 30, "A signal handler can call fork() during read()")
{
  for (int i = 0; i < 4; i++)
    {
      uint64_t count;
      closing = i % 2;
      child = -1;
      timer = new_timer (i < 2 ? TFD_CLOEXEC : 0, 500, 50);
      set_alarm (fork_in_handler, SA_RESTART, 50, 0);
      ssize_t size = read (timer, &count, sizeof count);
      if (child == 0)
	{
	  /* The child was in the same read().  On Linux, that fails if the
	     handler has closed the timer. */
	  CHECK (closing || size == sizeof count);
#ifdef __CYGWIN__
	  if (!closing)
	    {
	      /* A new child still opens some handles in other threads. */
	      int handles;
	      do
		{
		  handles = count_handles ();
		  sleep_ms (200);
		}
	      while (count_handles () != handles);
	      CHECK (close (timer) == 0);
	      CHECK (count_handles () < handles);
	    }
#endif
	  _exit (0);
	}
      CHECK (size == sizeof count && count > 0);
      CHECK (succeeds (child));
      CHECK (close (timer) == 0);
    }
}

/* Closing it while other threads use it */

static void *
close_later (void *fd)
{
  sleep_ms (300);
  CHECK (close (*(int *) fd) == 0);
  /* Something else gets the values of its handles. */
  for (int i = 0; i < 20; i++)
    {
      int fds[2];
      CHECK (pipe (fds) == 0);
    }
  return NULL;
}

FIX (closed_in_read, 30, "read() goes on if another thread closes the timer")
{
  double begin = now ();
  int fd = new_timer (0, 700, 0);
  pthread_t thread = start_thread (close_later, &fd);
  CHECK (read_count (fd) == 1);
  CHECK (took (begin, 700));
  CHECK (ends (thread, 20000));
}

static struct
{
  int fd;
  bool nonblocking;
  volatile bool stop;
} shared;

static void
open_shared (void)
{
  shared.fd = new_timer (0, 1, 1);
  set_nonblocking (shared.fd, shared.nonblocking);
}

static void *
keep_reading (void *unused UNUSED)
{
  while (!shared.stop)
    {
      uint64_t count;
      CHECK (read (shared.fd, &count, sizeof count) == sizeof count
	     || errno == EAGAIN || errno == EBADF);
    }
  return NULL;
}

static void *
keep_setting (void *unused UNUSED)
{
  struct itimerspec times = { { 0, 1000000 }, { 0, 1000000 } }, old;
  while (!shared.stop)
    {
      CHECK (timerfd_settime (shared.fd, 0, &times, &old) == 0
	     || errno == EBADF);
      CHECK (timerfd_gettime (shared.fd, &old) == 0 || errno == EBADF);
    }
  return NULL;
}

static void *
keep_polling (void *unused UNUSED)
{
  while (!shared.stop)
    {
      struct pollfd p = { shared.fd, POLLIN, 0 };
      CHECK (poll (&p, 1, 1) >= 0);
    }
  return NULL;
}

RARE (closed_while_used, 30, "A timer can be closed while threads use it")
{
  enum { COUNT = 4 };
  void *(*const run[COUNT]) (void *) = { keep_reading, keep_reading,
					 keep_setting, keep_polling };
  for (int i = 0; i < 2; i++)
    {
      pthread_t threads[COUNT];
      shared.nonblocking = i;
      shared.stop = false;
      open_shared ();
      for (int j = 0; j < COUNT; j++)
	{
	  threads[j] = start_thread (run[j], NULL);
	}
      for (double end = now () + 1500; now () < end;)
	{
	  spin_ms (rand () % 100 / 1e3);
	  CHECK (close (shared.fd) == 0);
	  open_shared ();
	}
      shared.stop = true;
      for (int j = 0; j < COUNT; j++)
	{
	  CHECK (ends (threads[j], 20000));
	}
      CHECK (close (shared.fd) == 0);
    }
}

#ifdef __CYGWIN__
TEST (keeps_nothing, 60, "A timer leaves no handles behind")
{
  int handles = 0;
  for (int i = 0; i < 60; i++)
    {
      if (i == 20)
	{
	  handles = count_handles ();
	}
      int fd = new_timer (i % 2 ? TFD_CLOEXEC : 0, 1, 0);
      read_count (fd);
      CHECK (close (dup (fd)) == 0);
      CHECK (close (fd) == 0);
    }
  CHECK (count_handles () < handles + 20);
}

/* On Linux, only few kernels have this. */
FIX (set_ticks, 30, "TFD_IOC_SET_TICKS sets what read() returns")
{
  uint64_t ticks = 5, none = 0;
  int fd = new_timer (0, 0, 0);
  CHECK (ioctl (fd, TFD_IOC_SET_TICKS, &ticks) == 0);
  CHECK (readable (fd, 0));
  CHECK (read_count (fd) == 5);
  CHECK (ioctl (fd, TFD_IOC_SET_TICKS, &none) == -1 && errno == EINVAL);
  CHECK (ioctl (fd, TFD_IOC_SET_TICKS, invalid) == -1 && errno == EFAULT);
}
#endif
