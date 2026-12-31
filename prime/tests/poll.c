/* poll.c: Do select(), pselect(), poll() and ppoll() tell the truth, in time,
   and without wasting CPU time?

   The terminals, sockets, FIFOs and timers have more tests in other files. */

#ifdef __CYGWIN__
/* The default is 64. */
#define FD_SETSIZE 1024
#endif
#include "test.h"
#ifdef __CYGWIN__
#include <io.h>
#endif
#include <netinet/in.h>
#include <pty.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <termios.h>

/* What poll() reports at the end of a file.  On Cygwin, there is also POLLIN,
   for programs that only look for that. */
#ifdef __CYGWIN__
#define AT_END (POLLIN | POLLHUP)
#else
#define AT_END POLLHUP
#endif

/* Each of these four waits for one descriptor.  They return POLLIN or POLLOUT
   if it's ready, 0 if the time is up, or -1. */

static int
wait_pselect (int fd, int event, const struct timespec *timeout,
	      const sigset_t *mask)
{
  fd_set set, *in = event == POLLIN ? &set : NULL;
  FD_ZERO (&set);
  FD_SET (fd, &set);
  int res = pselect (fd + 1, in, in ? NULL : &set, NULL, timeout, mask);
  /* What isn't ready must be gone from the set. */
  CHECK (res < 0 || res == !!FD_ISSET (fd, &set));
  return res > 0 ? event : res;
}

static int
wait_select (int fd, int event, const struct timespec *timeout,
	     const sigset_t *mask UNUSED)
{
  struct timeval tv;
  fd_set set, *in = event == POLLIN ? &set : NULL;
  FD_ZERO (&set);
  FD_SET (fd, &set);
  if (timeout)
    {
      tv.tv_sec = timeout->tv_sec;
      tv.tv_usec = timeout->tv_nsec / 1000;
    }
  int res = select (fd + 1, in, in ? NULL : &set, NULL, timeout ? &tv : NULL);
  CHECK (res < 0 || res == !!FD_ISSET (fd, &set));
  return res > 0 ? event : res;
}

static int
wait_ppoll (int fd, int event, const struct timespec *timeout,
	    const sigset_t *mask)
{
  struct pollfd p = { fd, event, 0 };
  int res = ppoll (&p, 1, timeout, mask);
  return res > 0 ? p.revents : res;
}

static int
wait_poll (int fd, int event, const struct timespec *timeout,
	   const sigset_t *mask UNUSED)
{
  struct pollfd p = { fd, event, 0 };
  int ms = !timeout ? -1
	   : timeout->tv_sec >= INT_MAX / 1000 ? INT_MAX
	   : timeout->tv_sec * 1000 + (timeout->tv_nsec + 999999) / 1000000;
  int res = poll (&p, 1, ms);
  return res > 0 ? p.revents : res;
}

typedef int wait_function (int, int, const struct timespec *, const sigset_t *);

/* The first two have a signal mask. */
enum { WITH_MASK = 2, ALL = 4 };
static wait_function *const wait_with[ALL] = { wait_pselect, wait_ppoll,
					       wait_select, wait_poll };

/* Return whether at least ms milliseconds have gone by.  The clocks which are
   compared here may round. */
static bool
took (double begin, double ms)
{
  return now () - begin > ms - 0.1;
}

/* What another thread does later, and whether it has begun with that */
static struct
{
  void (*act) (int, int);
  int a, b;
  volatile bool begun;
} later;

static void *
act_later (void *unused UNUSED)
{
  sleep_ms (100);
  later.begun = true;
  later.act (later.a, later.b);
  return NULL;
}

/* Let another thread call act (a, b) after 100 ms, when this one waits. */
static void
do_later (void (*act) (int, int), int a, int b)
{
  later.act = act;
  later.a = a;
  later.b = b;
  later.begun = false;
  pthread_detach (start_thread (act_later, NULL));
}

static void
write_byte (int fd, int unused UNUSED)
{
  CHECK (write (fd, "x", 1) == 1);
}

static void
read_byte (int fd)
{
  char c;
  CHECK (read (fd, &c, 1) == 1);
}

static void
close_fd (int fd, int unused UNUSED)
{
  CHECK (close (fd) == 0);
}

static void
replace (int new, int fd)
{
  CHECK (dup2 (new, fd) == fd);
}

/* Return a descriptor of a new pipe, from which there is nothing to read. */
static int
idle_pipe (void)
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  return fds[0];
}

/* Return one which is always ready for reading. */
static int
ready_pipe (void)
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  write_byte (fds[1], 0);
  return fds[0];
}

static void
make_pipe (int fds[2])
{
  CHECK (pipe (fds) == 0);
}

static void
make_fifo (int fds[2])
{
  CHECK (mkfifo ("fifo", 0600) == 0);
  CHECK ((fds[0] = open ("fifo", O_RDONLY | O_NONBLOCK)) >= 0);
  CHECK ((fds[1] = open ("fifo", O_WRONLY)) >= 0);
  set_nonblocking (fds[0], false);
  CHECK (unlink ("fifo") == 0);
}

/* Pipes and FIFOs must behave the same, but have different code. */
enum { PIPES = 2 };
static void (*const make_pipes[PIPES]) (int[2]) = { make_pipe, make_fifo };

/* What is ready, and how long do they wait? */

TEST (ready, 30, "All four functions tell what is ready")
{
  int fds[2];
  const struct timespec none = { 0, 0 };
  CHECK (pipe (fds) == 0);
  for (int i = 0; i < ALL; i++)
    {
      CHECK (wait_with[i] (fds[0], POLLIN, &none, NULL) == 0);
      CHECK (wait_with[i] (fds[1], POLLOUT, &none, NULL) == POLLOUT);
      write_byte (fds[1], 0);
      CHECK (wait_with[i] (fds[0], POLLIN, &none, NULL) == POLLIN);
      read_byte (fds[0]);
    }
}

TEST (always_ready, 30, "Files and /dev/null are always ready")
{
  int fds[2] = { open ("/dev/null", O_RDWR), open ("file", O_RDWR | O_CREAT,
						   0600) };
  for (int i = 0; i < 2; i++)
    {
      CHECK (fds[i] >= 0);
      CHECK (poll_one (fds[i], POLLIN | POLLOUT, -1) == (POLLIN | POLLOUT));
      CHECK (wait_select (fds[i], POLLIN, NULL, NULL) == POLLIN);
      CHECK (wait_select (fds[i], POLLOUT, NULL, NULL) == POLLOUT);
    }
}

TEST (counts, 30, "select() counts bits, and poll() counts descriptors")
{
  int sockets[2], idle = idle_pipe ();
  fd_set in, out;
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
  write_byte (sockets[1], 0);
  CHECK (readable (sockets[0], 20000));
  FD_ZERO (&in);
  FD_SET (sockets[0], &in);
  FD_SET (idle, &in);
  FD_ZERO (&out);
  FD_SET (sockets[0], &out);
  CHECK (select (FD_SETSIZE, &in, &out, NULL, NULL) == 2);
  CHECK (FD_ISSET (sockets[0], &in) && FD_ISSET (sockets[0], &out));
  CHECK (!FD_ISSET (idle, &in));

  /* The same descriptor can be there more than once. */
  struct pollfd p[] = { { sockets[0], POLLIN | POLLOUT, 0 },
			{ idle, POLLIN, 0 },
			{ sockets[0], POLLOUT, 0 },
			{ sockets[0], 0, 0 } };
  CHECK (poll (p, 4, -1) == 2);
  CHECK (p[0].revents == (POLLIN | POLLOUT) && p[1].revents == 0);
  CHECK (p[2].revents == POLLOUT && p[3].revents == 0);
}

TEST (no_wait, 30, "With a timeout of 0, they don't wait")
{
  const struct timespec none = { 0, 0 };
  int idle = idle_pipe ();
  /* If each of them waited for a tick of the timer, this would take 31 s. */
  for (int i = 0; i < 2000; i++)
    {
      CHECK (wait_with[i % ALL] (idle, POLLIN, &none, NULL) == 0);
    }
}

FIX (short_timeout, 30, "They wait at least as long as told")
{
  static const double timeouts[] = { 0.3, 0.9, 1.9, 20.5, 100 };
  int idle = idle_pipe ();
  for (size_t i = 0; i < sizeof timeouts / sizeof *timeouts; i++)
    {
      struct timespec timeout = milliseconds (timeouts[i]);
      for (int j = 0; j < ALL; j++)
	{
	  double begin = now ();
	  CHECK (wait_with[j] (idle, POLLIN, &timeout, NULL) == 0);
	  CHECK (took (begin, timeouts[i]));
	}
    }
}

TEST (no_descriptors, 30, "They can wait without any descriptor")
{
  struct timespec ts = milliseconds (50);
  /* Linux accepts a second or more in tv_usec, too. */
  struct timeval tv = { 0, 1050000 };
  double begin = now ();
  CHECK (select (0, NULL, NULL, NULL, &tv) == 0);
  CHECK (took (begin, 1050));
  begin = now ();
  CHECK (pselect (0, NULL, NULL, NULL, &ts, NULL) == 0);
  CHECK (took (begin, 50));
  begin = now ();
  CHECK (poll (NULL, 0, 50) == 0);
  CHECK (took (begin, 50));
  begin = now ();
  CHECK (ppoll (NULL, 0, &ts, NULL) == 0);
  CHECK (took (begin, 50));
}

FIX (long_timeout, 30, "They don't end early if the timeout is very long")
{
  static const struct timespec timeouts[] = {
    { 2147483, 648000000 },	/* 2^31 ms */
    { 4294967, 296000000 },	/* 2^32 ms, which is 0 in 32 bits */
    { 9300000000000, 0 },	/* 2^63 us are a bit less */
    { INT64_MAX, 999999999 }
  };
  int fds[2];
  CHECK (pipe (fds) == 0);
  for (int i = -1; i < (int) (sizeof timeouts / sizeof *timeouts); i++)
    {
      for (int j = 0; j < ALL; j++)
	{
	  do_later (write_byte, fds[1], 0);
	  CHECK (wait_with[j] (fds[0], POLLIN, i < 0 ? NULL : &timeouts[i],
			       NULL) == POLLIN);
	  CHECK (later.begun);
	  read_byte (fds[0]);
	}
    }
}

FIX (invalid_timeout, 30, "They fail with EINVAL if the timeout is invalid")
{
  static const struct timespec ts[] = { { -1, 0 }, { 0, -1 },
					{ 0, 1000000000 } };
  struct timeval tv[] = { { -1, 0 }, { 0, -1 } };
  for (int i = 0; i < 3; i++)
    {
      CHECK (ppoll (NULL, 0, &ts[i], NULL) == -1 && errno == EINVAL);
      CHECK (pselect (0, NULL, NULL, NULL, &ts[i], NULL) == -1
	     && errno == EINVAL);
    }
  for (int i = 0; i < 2; i++)
    {
      CHECK (select (0, NULL, NULL, NULL, &tv[i]) == -1 && errno == EINVAL);
    }
  tv[0] = (struct timeval) { 0, 0 };
  CHECK (select (-1, NULL, NULL, NULL, &tv[0]) == -1 && errno == EINVAL);
}

#ifdef __CYGWIN__
static volatile LONGLONG set_back;

static void WINAPI
fake_time (LONGLONG *t)
{
  GetSystemTimeAsFileTime ((FILETIME *) t);
  *t -= set_back;
}

static void
set_clock_back (int seconds, int unused UNUSED)
{
  set_back = seconds * 10000000LL;
}

FIX (clock_set_back, 30, "They don't wait longer if the clock is set back")
{
  /* Really setting it would disturb other programs.  So overwrite the function
     that the DLL asks for the time, in this process only, with
       mov rax, fake_time; jmp rax */
  unsigned char code[12] = { 0x48, 0xb8, [10] = 0xff, 0xe0 };
  void *address = fake_time;
  void *function = GetProcAddress (GetModuleHandleA ("kernel32.dll"),
				   "GetSystemTimePreciseAsFileTime");
  DWORD old;
  memcpy (code + 2, &address, sizeof address);
  CHECK (VirtualProtect (function, sizeof code, PAGE_EXECUTE_READWRITE, &old));
  memcpy (function, code, sizeof code);

  time_t before = time (NULL);
  int idle = idle_pipe ();
  double begin = now ();
  do_later (set_clock_back, 3600, 0);
  CHECK (poll_one (idle, POLLIN, 300) == 0);
  CHECK (took (begin, 300));
  while (!set_back)
    {
      sleep_ms (1);
    }
  CHECK (time (NULL) < before);
}
#endif

TEST (soon, 30, "poll() returns as soon as somebody writes to a pipe")
{
  enum { COUNT = 200, DELAY = 2 };
  int there[2], back[2], count = 0;
  CHECK (pipe (there) == 0 && pipe (back) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      for (;;)
	{
	  CHECK (readable (there[0], -1));
	  read_byte (there[0]);
	  /* Now the parent has stopped looking all the time, and sleeps. */
	  spin_ms (DELAY);
	  write_byte (back[1], 0);
	}
    }
  /* If nothing woke it up, it would only look at the ticks of the system timer,
     so each round would take 15.6 ms.  Then this would take too long. */
  while (count < COUNT)
    {
      double begin = now ();
      write_byte (there[1], 0);
      CHECK (readable (back[0], -1));
      read_byte (back[0]);
      count += now () - begin < 10;
    }
}

/* Signals */

static void
block (int sig)
{
  sigset_t set;
  sigemptyset (&set);
  sigaddset (&set, sig);
  CHECK (sigprocmask (SIG_BLOCK, &set, NULL) == 0);
}

static bool
is_blocked (int sig)
{
  sigset_t set;
  CHECK (sigprocmask (SIG_BLOCK, NULL, &set) == 0);
  return sigismember (&set, sig);
}

static void
send_signal (int sig, int unused UNUSED)
{
  CHECK (kill (getpid (), sig) == 0);
}

TEST (interrupted, 30, "A signal ends the wait, even with SA_RESTART")
{
  int idle = idle_pipe ();
  struct timespec minute = { 60, 0 };
  for (int i = 0; i < ALL * 2; i++)
    {
      signals = 0;
      set_alarm (count_signal, i % 2 ? SA_RESTART : 0, 50, 1000);
      CHECK (wait_with[i / 2] (idle, POLLIN, i % 2 ? NULL : &minute, NULL) == -1
	     && errno == EINTR);
      CHECK (signals > 0);
    }
}

TEST (mask_lets_in, 30, "pselect() and ppoll() let a blocked signal in")
{
  int idle = idle_pipe ();
  sigset_t none;
  sigemptyset (&none);
  handle_signal (SIGUSR1, count_signal, 0);
  block (SIGUSR1);
  for (int i = 0; i < WITH_MASK; i++)
    {
      signals = 0;
      CHECK (raise (SIGUSR1) == 0);
      CHECK (signals == 0);
      CHECK (wait_with[i] (idle, POLLIN, NULL, &none) == -1 && errno == EINTR);
      CHECK (signals == 1);
      CHECK (is_blocked (SIGUSR1));
    }
}

TEST (mask_keeps_out, 30, "pselect() and ppoll() keep a signal out")
{
  int idle = idle_pipe ();
  struct timespec timeout = milliseconds (300);
  sigset_t all;
  sigfillset (&all);
  handle_signal (SIGUSR1, count_signal, 0);
  for (int i = 0; i < WITH_MASK; i++)
    {
      signals = 0;
      double begin = now ();
      do_later (send_signal, SIGUSR1, 0);
      CHECK (wait_with[i] (idle, POLLIN, &timeout, &all) == 0);
      CHECK (took (begin, 300));
      while (signals == 0)
	{
	  sleep_ms (1);
	}
      CHECK (!is_blocked (SIGUSR1) && !is_blocked (SIGTERM));
    }
}

FIX (mask_after_fault, 30, "An invalid pointer doesn't change the signal mask")
{
  struct timespec timeout = { 0, 0 };
  sigset_t all;
  sigfillset (&all);
  CHECK (ppoll (invalid, 1, &timeout, &all) == -1 && errno == EFAULT);
  CHECK (!is_blocked (SIGUSR1));
  CHECK (pselect (1, invalid, NULL, NULL, &timeout, &all) == -1
	 && errno == EFAULT);
  CHECK (!is_blocked (SIGUSR1));
}

FIX (fault, 30, "They fail with EFAULT if a pointer is invalid")
{
  struct timeval tv = { 0, 0 };
  struct timespec ts = { 0, 0 };
  CHECK (poll (invalid, 1, 0) == -1 && errno == EFAULT);
  CHECK (ppoll (invalid, 1, &ts, NULL) == -1 && errno == EFAULT);
  CHECK (ppoll (NULL, 0, &ts, invalid) == -1 && errno == EFAULT);
  CHECK (select (1, invalid, NULL, NULL, &tv) == -1 && errno == EFAULT);
  CHECK (select (1, NULL, invalid, NULL, &tv) == -1 && errno == EFAULT);
  CHECK (select (1, NULL, NULL, invalid, &tv) == -1 && errno == EFAULT);
  CHECK (pselect (1, invalid, NULL, NULL, &ts, NULL) == -1 && errno == EFAULT);
  CHECK (pselect (0, NULL, NULL, NULL, &ts, invalid) == -1 && errno == EFAULT);
#ifdef __CYGWIN__
  /* With glibc, these crash, because it copies the timeout itself. */
  CHECK (ppoll (NULL, 0, invalid, NULL) == -1 && errno == EFAULT);
  CHECK (select (0, NULL, NULL, NULL, invalid) == -1 && errno == EFAULT);
  CHECK (pselect (0, NULL, NULL, NULL, invalid, NULL) == -1
	 && errno == EFAULT);
#endif
}

TEST (handler_leaves, 30, "The handler of a signal can leave with siglongjmp()")
{
  static volatile int i;
  int fds[2];
  CHECK (pipe (fds) == 0);
#ifdef __CYGWIN__
  int handles = 0;
#endif
  for (i = 0; i < 40; i++)
    {
#ifdef __CYGWIN__
      if (i == 10)
	{
	  handles = count_handles ();
	}
#endif
      if (!sigsetjmp (jump_target, 1))
	{
	  set_alarm (jump, 0, 10, 1000);
	  wait_with[i % ALL] (fds[0], POLLIN, NULL, NULL);
	  CHECK (!"reached");
	}
    }
  stop_alarm ();
#ifdef __CYGWIN__
  CHECK (count_handles () < handles + 15);
#endif
  CHECK (poll_one (fds[0], POLLIN, 20) == 0);
  write_byte (fds[1], 0);
  CHECK (readable (fds[0], -1));
}

static void
wait_in_handler (int sig UNUSED)
{
  int idle = idle_pipe ();
  double begin = now ();
  CHECK (poll_one (idle, POLLIN, 100) == 0);
  CHECK (took (begin, 100));
  signals++;
}

TEST (handler_waits, 30, "The handler of a signal can call poll(), too")
{
  int idle = idle_pipe ();
  struct timespec minute = { 60, 0 };
  for (int i = 0; i < ALL; i++)
    {
      signals = 0;
      set_alarm (wait_in_handler, 0, 50, 1000);
      CHECK (wait_with[i] (idle, POLLIN, &minute, NULL) == -1
	     && errno == EINTR);
      CHECK (signals > 0);
    }
}

static volatile bool waiting;

static void *
wait_forever (void *function)
{
  int idle = idle_pipe ();
  waiting = true;
  (*(wait_function *const *) function) (idle, POLLIN, NULL, NULL);
  CHECK (!"reached");
  return NULL;
}

TEST (cancelled, 30, "pthread_cancel() ends a thread that waits")
{
  for (int i = 0; i < ALL; i++)
    {
      waiting = false;
      pthread_t thread = start_thread (wait_forever, (void *) &wait_with[i]);
      while (!waiting)
	{
	  sleep_ms (1);
	}
      sleep_ms (50);
      CHECK (pthread_cancel (thread) == 0);
      CHECK (ends (thread, 20000));
    }
}

/* Hangups */

FIX (hangup, 30, "poll() reports a hangup of pipes and FIFOs")
{
  for (int i = 0; i < PIPES; i++)
    {
      int fds[2];
      make_pipes[i] (fds);
      /* If events is 0, it only waits for a hangup. */
      CHECK (poll_one (fds[0], 0, 0) == 0);
      do_later (close_fd, fds[1], 0);
      CHECK (poll_one (fds[0], 0, -1) == POLLHUP);
      CHECK (later.begun);
      CHECK (poll_one (fds[0], POLLIN, -1) == AT_END);
      CHECK (poll_one (fds[0], POLLPRI, -1) == POLLHUP);
      CHECK (close (fds[0]) == 0);
    }
}

FIX (hangup_after_data, 30, "A hangup doesn't hide what can still be read")
{
  for (int i = 0; i < PIPES; i++)
    {
      int fds[2];
      make_pipes[i] (fds);
      write_byte (fds[1], 0);
      /* Data isn't a hangup. */
      CHECK (poll_one (fds[0], 0, 50) == 0);
      CHECK (poll_one (fds[0], POLLIN, -1) == POLLIN);
      CHECK (close (fds[1]) == 0);
      /* On Linux, there is a POLLHUP already now. */
      CHECK (poll_one (fds[0], POLLIN, -1) & POLLIN);
      read_byte (fds[0]);
      CHECK (poll_one (fds[0], POLLIN, -1) == AT_END);
      CHECK (close (fds[0]) == 0);
    }
}

FIX (reader_closed, 30, "poll() reports POLLERR if nobody can read anymore")
{
  for (int i = 0; i < PIPES; i++)
    {
      int fds[2];
      make_pipes[i] (fds);
      CHECK (poll_one (fds[1], 0, 0) == 0);
      do_later (close_fd, fds[0], 0);
      CHECK (poll_one (fds[1], 0, -1) == POLLERR);
      CHECK (later.begun);
      CHECK (poll_one (fds[1], POLLOUT, -1) == (POLLOUT | POLLERR));
      CHECK (close (fds[1]) == 0);
    }
}

TEST (no_exception, 30, "For select(), a hangup isn't an exception")
{
  for (int i = 0; i < PIPES; i++)
    {
      int fds[2];
      struct timeval timeout = { 0, 50000 };
      fd_set set;
      make_pipes[i] (fds);
      CHECK (close (fds[1]) == 0);
      FD_ZERO (&set);
      FD_SET (fds[0], &set);
      CHECK (select (fds[0] + 1, NULL, NULL, &set, &timeout) == 0);
      CHECK (!FD_ISSET (fds[0], &set));
      /* But the end of the file can be read. */
      CHECK (wait_select (fds[0], POLLIN, NULL, NULL) == POLLIN);
      CHECK (close (fds[0]) == 0);
    }
}

/* Space for writing */

static char data[1 << 16];

/* Write records to a nonblocking pipe until it takes no more. */
static void
fill (int fd, int size)
{
  while (write (fd, data, size) > 0)
    {
    }
  CHECK (errno == EAGAIN);
}

static void
read_all (int fd, int size)
{
  while (size > 0)
    {
      ssize_t n = read (fd, data, size);
      CHECK (n > 0);
      size -= n;
    }
}

FIX (full, 30, "A pipe or FIFO is only writable if PIPE_BUF bytes fit")
{
  for (int i = 0; i < PIPES; i++)
    {
      int fds[2];
      make_pipes[i] (fds);
      set_nonblocking (fds[1], true);
      fill (fds[1], 1000);
      CHECK (!writable (fds[1], 50));
      CHECK (wait_select (fds[1], POLLOUT, &(struct timespec) { 0, 0 }, NULL)
	     == 0);
      /* Now another record fits, but not PIPE_BUF bytes. */
      read_all (fds[0], 1000);
      CHECK (!writable (fds[1], 50));
      read_all (fds[0], PIPE_BUF);
      CHECK (writable (fds[1], -1));
      CHECK (write (fds[1], data, PIPE_BUF) == PIPE_BUF);
      CHECK (close (fds[0]) == 0 && close (fds[1]) == 0);
    }
}

FIX (writable_is_true, 30, "If a pipe is writable, write() doesn't fail")
{
  for (int i = 0; i < PIPES; i++)
    {
      int fds[2], used = 0;
      make_pipes[i] (fds);
      set_nonblocking (fds[1], true);
      for (int j = 0; j < 3000; j++)
	{
	  if (writable (fds[1], 0))
	    {
	      int size = 1 + rand () % PIPE_BUF;
	      CHECK (write (fds[1], data, size) == size);
	      used += size;
	    }
	  else
	    {
	      CHECK (used > 0);
	      int size = 1 + rand () % (used < PIPE_BUF ? used : PIPE_BUF);
	      read_all (fds[0], size);
	      used -= size;
	    }
	}
      CHECK (close (fds[0]) == 0 && close (fds[1]) == 0);
    }
}

static void *
read_much (void *fd)
{
#ifdef __CYGWIN__
  /* Do it like a Windows program, for which Cygwin makes the pipe blocking.
     Then the size of what it waits for counts as used space. */
  HANDLE pipe = (HANDLE) get_osfhandle (*(int *) fd);
  DWORD mode = PIPE_READMODE_BYTE | PIPE_WAIT, size;
  OVERLAPPED overlapped = { 0 };
  CHECK (SetNamedPipeHandleState (pipe, &mode, NULL, NULL));
  CHECK (ReadFile (pipe, data, sizeof data, NULL, &overlapped)
	 || GetLastError () == ERROR_IO_PENDING);
  CHECK (GetOverlappedResult (pipe, &overlapped, &size, TRUE) && size == 1);
#else
  CHECK (read (*(int *) fd, data, sizeof data) == 1);
#endif
  return NULL;
}

TEST (reader_waits, 30, "A pipe is writable while somebody waits for data")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  for (int i = 0; i < 5; i++)
    {
      pthread_t thread = start_thread (read_much, &fds[0]);
      sleep_ms (100);
      CHECK (writable (fds[1], 0));
      write_byte (fds[1], 0);
      CHECK (ends (thread, 20000));
    }
}

#ifdef __CYGWIN__
/* Start this test again in a new process, as a Windows program would do it,
   with a pipe of that size as stderr.  Return whether it succeeds. */
static bool
run_with_native_pipe (int size)
{
  char path[MAX_PATH], command[MAX_PATH + 20], name[60];
  SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
  STARTUPINFOA start = { .cb = sizeof start, .dwFlags = STARTF_USESTDHANDLES };
  PROCESS_INFORMATION process;
  DWORD status;

  CHECK (GetModuleFileNameA (NULL, path, sizeof path));
  snprintf (command, sizeof command, "\"%s\" native_pipe", path);
  snprintf (name, sizeof name, "\\\\.\\pipe\\poll-%d-%d", getpid (), size);
  CHECK (SetEnvironmentVariableA ("NATIVE_PIPE", "1"));
  HANDLE reader = CreateNamedPipeA (name, PIPE_ACCESS_INBOUND, PIPE_TYPE_BYTE,
				    1, size, size, 0, NULL);
  CHECK (reader != INVALID_HANDLE_VALUE);
  start.hStdError = CreateFileA (name, GENERIC_WRITE | FILE_READ_ATTRIBUTES, 0,
				 &inherit, OPEN_EXISTING, 0, NULL);
  start.hStdOutput = CreateFileA ("nul", GENERIC_WRITE, 0, &inherit,
				  OPEN_EXISTING, 0, NULL);
  CHECK (CreateProcessA (NULL, command, NULL, NULL, TRUE, 0, NULL, NULL, &start,
			 &process));
  CloseHandle (start.hStdError);
  CHECK (WaitForSingleObject (process.hProcess, INFINITE) == WAIT_OBJECT_0);
  CHECK (GetExitCodeProcess (process.hProcess, &status));
  CloseHandle (reader);
  return status == 0;
}

TEST (native_pipe, 60, "A small pipe of a Windows program is writable if empty")
{
  if (getenv ("NATIVE_PIPE"))
    {
      CHECK (writable (STDERR_FILENO, 0));
      return;
    }
  CHECK (run_with_native_pipe (65536));
  CHECK (run_with_native_pipe (100));
  /* ninja makes such ones. */
  CHECK (run_with_native_pipe (0));
}
#endif

/* Invalid descriptors */

FIX (not_open, 30, "poll() returns at once if a descriptor isn't open")
{
  int idle = idle_pipe ();
  struct pollfd p[] = { { 500, POLLIN, 0 }, { idle, POLLIN, 0 } };
  CHECK (poll (p, 2, -1) == 1);
  CHECK (p[0].revents == POLLNVAL && p[1].revents == 0);
}

FIX (huge_number, 30, "The number of a descriptor that isn't open may be huge")
{
  static const int numbers[] = { 3199, 3200, 100000, 10000000, INT_MAX };
  int pipe = ready_pipe ();
  for (size_t i = 0; i < sizeof numbers / sizeof *numbers; i++)
    {
      struct pollfd p[] = { { numbers[i], POLLIN, 0 }, { pipe, POLLIN, 0 } };
      CHECK (poll (p, 2, -1) == 2);
      CHECK (p[0].revents == POLLNVAL && p[1].revents == POLLIN);
    }
}

TEST (highest_number, 30, "They work with the highest possible number")
{
  int fds[2], highest = sysconf (_SC_OPEN_MAX) - 1;
  CHECK (pipe (fds) == 0);
  CHECK (dup2 (fds[0], highest) == highest);
  CHECK (poll_one (highest, POLLIN, 0) == 0);
  write_byte (fds[1], 0);
  CHECK (poll_one (highest, POLLIN, -1) == POLLIN);
  CHECK (dup2 (fds[0], FD_SETSIZE - 1) == FD_SETSIZE - 1);
  CHECK (wait_select (FD_SETSIZE - 1, POLLIN, NULL, NULL) == POLLIN);
}

TEST (ignored, 30, "poll() ignores negative descriptors")
{
  struct pollfd p[] = { { -1, POLLIN, POLLIN }, { INT_MIN, POLLIN, POLLIN } };
  double begin = now ();
  CHECK (poll (p, 2, 50) == 0);
  CHECK (took (begin, 50));
  CHECK (p[0].revents == 0 && p[1].revents == 0);
}

TEST (select_not_open, 30, "select() fails with EBADF if one isn't open")
{
  int fd = idle_pipe ();
  CHECK (close (fd) == 0);
  CHECK (wait_select (fd, POLLIN, NULL, NULL) == -1 && errno == EBADF);
  CHECK (wait_pselect (fd, POLLOUT, NULL, NULL) == -1 && errno == EBADF);
}

/* Many descriptors, and many kinds of them.  Windows can only wait for 64
   objects at once. */

/* Check that poll() finds each one of these sockets or pipes. */
static void
check_many (int readers[], int writers[], int count)
{
  struct pollfd p[count];
  for (int i = 0; i < count; i++)
    {
      p[i] = (struct pollfd) { readers[i], POLLIN, 0 };
    }
  CHECK (poll (p, count, 50) == 0);
  for (int i = 0; i < count; i += i < 62 || i > 65 ? 9 : 1)
    {
      do_later (write_byte, writers[i], 0);
      CHECK (poll (p, count, -1) == 1);
      CHECK (later.begun);
      CHECK (p[i].revents == POLLIN);
      read_byte (readers[i]);
    }
}

TEST (many_pipes, 60, "poll() can wait for many pipes")
{
  enum { COUNT = 150 };
  int readers[COUNT], writers[COUNT];
  for (int i = 0; i < COUNT; i++)
    {
      int fds[2];
      CHECK (pipe (fds) == 0);
      readers[i] = fds[0];
      writers[i] = fds[1];
    }
  check_many (readers, writers, COUNT);
}

TEST (many_sockets, 60, "poll() can wait for many sockets")
{
  enum { COUNT = 150 };
  int sockets[COUNT];
  for (int i = 0; i < COUNT; i++)
    {
      /* A UDP socket which is connected to itself */
      struct sockaddr_in address = { .sin_family = AF_INET };
      socklen_t size = sizeof address;
      address.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
      CHECK ((sockets[i] = socket (AF_INET, SOCK_DGRAM, 0)) >= 0);
      CHECK (bind (sockets[i], (void *) &address, size) == 0);
      CHECK (getsockname (sockets[i], (void *) &address, &size) == 0);
      CHECK (connect (sockets[i], (void *) &address, size) == 0);
    }
  check_many (sockets, sockets, COUNT);
}

/* One descriptor of each kind, and how to make it readable */
enum { PIPE, FIFO, SOCKET, MASTER, SLAVE, TIMER, SIGNAL, KINDS };
static int kinds[KINDS], other_ends[KINDS];

static void
make_kinds (void)
{
  int fds[2];
  struct termios raw;
  sigset_t set;

  CHECK (pipe (fds) == 0);
  kinds[PIPE] = fds[0];
  other_ends[PIPE] = fds[1];
  make_fifo (fds);
  kinds[FIFO] = fds[0];
  other_ends[FIFO] = fds[1];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  kinds[SOCKET] = fds[0];
  other_ends[SOCKET] = fds[1];
  CHECK (openpty (&fds[0], &fds[1], NULL, NULL, NULL) == 0);
  CHECK (tcgetattr (fds[1], &raw) == 0);
  cfmakeraw (&raw);
  CHECK (tcsetattr (fds[1], TCSANOW, &raw) == 0);
  kinds[MASTER] = other_ends[SLAVE] = fds[0];
  kinds[SLAVE] = other_ends[MASTER] = fds[1];
  CHECK ((kinds[TIMER] = timerfd_create (CLOCK_MONOTONIC, 0)) >= 0);
  block (SIGUSR1);
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  CHECK ((kinds[SIGNAL] = signalfd (-1, &set, 0)) >= 0);
}

static void
make_readable (int kind, int unused UNUSED)
{
  struct itimerspec soon = { { 0, 0 }, { 0, 1 } };
  switch (kind)
    {
    case TIMER:
      CHECK (timerfd_settime (kinds[TIMER], 0, &soon, NULL) == 0);
      break;
    case SIGNAL:
      CHECK (kill (getpid (), SIGUSR1) == 0);
      break;
    default:
      write_byte (other_ends[kind], 0);
    }
}

/* Read what make_readable() has made. */
static void
read_kind (int kind)
{
  char buffer[sizeof (struct signalfd_siginfo)];
  CHECK (read (kinds[kind], buffer, sizeof buffer) > 0);
}

TEST (all_kinds, 60, "poll() and select() can wait for all kinds of files")
{
  make_kinds ();
  for (int i = 0; i < KINDS * 2; i++)
    {
      int kind = i / 2;
      struct pollfd p[KINDS];
      fd_set set;
      FD_ZERO (&set);
      for (int j = 0; j < KINDS; j++)
	{
	  p[j] = (struct pollfd) { kinds[j], POLLIN, 0 };
	  FD_SET (kinds[j], &set);
	}
      do_later (make_readable, kind, 0);
      CHECK ((i % 2 ? poll (p, KINDS, -1)
	      : select (FD_SETSIZE, &set, NULL, NULL, NULL)) == 1);
      CHECK (later.begun);
      CHECK (i % 2 ? p[kind].revents == POLLIN : FD_ISSET (kinds[kind], &set));
      /* The others don't matter if one is ready already. */
      CHECK (poll (p, KINDS, -1) == 1 && p[kind].revents == POLLIN);
      read_kind (kind);
      CHECK (poll (p, KINDS, 0) == 0);
    }
}

TEST (idle, 30, "They use hardly any CPU time while they wait")
{
  enum { MS = 500 };
  make_kinds ();
  struct pollfd p[KINDS + 1];
  for (int i = 0; i < KINDS; i++)
    {
      p[i] = (struct pollfd) { kinds[i], POLLIN, 0 };
    }
  /* First all, then each one alone */
  for (int i = -1; i < KINDS; i++)
    {
      double begin = cpu_ms ();
      CHECK (poll (i < 0 ? p : &p[i], i < 0 ? KINDS : 1, MS) == 0);
      CHECK (cpu_ms () - begin < MS / 2);
    }
}

FIX (idle_writer, 30, "They use hardly any CPU time if a pipe stays full")
{
  enum { MS = 500 };
  for (int i = 0; i < PIPES; i++)
    {
      int fds[2];
      make_pipes[i] (fds);
      set_nonblocking (fds[1], true);
      fill (fds[1], 1000);
      double begin = cpu_ms ();
      CHECK (poll_one (fds[1], POLLOUT, MS) == 0);
      CHECK (cpu_ms () - begin < MS / 2);
      CHECK (close (fds[0]) == 0 && close (fds[1]) == 0);
    }
}

#ifdef __CYGWIN__
TEST (keeps_nothing, 60, "They leave no handles behind")
{
  int handles = 0;
  make_kinds ();
  for (int i = 0; i < 30; i++)
    {
      struct pollfd p[KINDS];
      for (int j = 0; j < KINDS; j++)
	{
	  p[j] = (struct pollfd) { kinds[j], POLLIN, 0 };
	}
      if (i == 10)
	{
	  handles = count_handles ();
	}
      CHECK (poll (p, KINDS, 20) == 0);
      for (int j = 0; j < KINDS; j++)
	{
	  CHECK (poll (&p[j], 1, 1) == 0);
	}
    }
  CHECK (count_handles () < handles + 15);
}

/* Another thread closes or replaces a descriptor meanwhile.  Linux doesn't
   notice this, but goes on waiting for the old file.  On Cygwin, that is closed
   by then, so there is nothing to wait for. */

FIX (closed_meanwhile, 30, "poll() notices that another thread closed a pipe")
{
  int idle = idle_pipe ();
  for (int i = 0; i < PIPES; i++)
    {
      int fds[2];
      make_pipes[i] (fds);
      struct pollfd p[] = { { fds[0], POLLIN, 0 }, { idle, POLLIN, 0 } };
      do_later (close_fd, fds[0], 0);
      CHECK (poll (p, 2, -1) == 1);
      CHECK (later.begun);
      CHECK (p[0].revents == POLLNVAL && p[1].revents == 0);

      make_pipes[i] (fds);
      do_later (close_fd, fds[0], 0);
      CHECK (wait_select (fds[0], POLLIN, NULL, NULL) == -1 && errno == EBADF);
      CHECK (later.begun);
    }
}

FIX (replaced_meanwhile, 30, "They go on with the new file after dup2()")
{
  int null = open ("/dev/null", O_RDWR);
  CHECK (null >= 0);
  for (int i = 0; i < PIPES * ALL; i++)
    {
      int fds[2];
      make_pipes[i / ALL] (fds);
      do_later (replace, null, fds[0]);
      CHECK (wait_with[i % ALL] (fds[0], POLLIN, NULL, NULL) == POLLIN);
      CHECK (later.begun);
    }
}
#endif

FIX (replaced_by_idle, 30, "After dup2(), the timeout is still the same")
{
  enum { MS = 500 };
  struct timespec timeout = milliseconds (MS);
  for (int i = 0; i < ALL; i++)
    {
      int fd = idle_pipe ();
      double cpu = cpu_ms (), begin = now ();
      do_later (replace, idle_pipe (), fd);
      CHECK (wait_with[i] (fd, POLLIN, &timeout, NULL) == 0);
      CHECK (took (begin, MS));
      CHECK (cpu_ms () - cpu < MS / 2);
    }
}

/* Races.  In these tests, too, another thread closes or replaces a descriptor
   while others use it, but at just the wrong moment.

   poll() first makes a list of the descriptors, starting with the lowest, and
   then looks at each of them, starting with the highest.  With a crowd of idle
   pipes, this takes a few ms, so that it's easy to hit something in between. */

enum { CROWD = 200 };
static struct pollfd crowd[CROWD + 1];	/* The last one is for the test. */
static double look_ms;			/* How long poll() needs for them */

static void
make_crowd (void)
{
  for (int i = 0; i < CROWD; i++)
    {
      crowd[i] = (struct pollfd) { idle_pipe (), POLLIN, 0 };
    }
  double begin = now ();
  CHECK (poll (crowd, CROWD, 0) == 0);
  look_ms = now () - begin;
}

/* What the other thread does to a descriptor */
static struct
{
  void (*act) (int, int);
  int a, b;
  double after;
  volatile bool ready, go;
} soon;

static void *
act_soon (void *unused UNUSED)
{
  soon.ready = true;
  while (!soon.go)
    {
    }
  spin_ms (soon.after);
  soon.act (soon.a, soon.b);
  return NULL;
}

/* Call poll() for the crowd and one more, while another thread calls act (a, b)
   at a random time during its first look. */
static int
poll_and (void (*act) (int, int), int a, int b, int timeout)
{
  soon.act = act;
  soon.a = a;
  soon.b = b;
  soon.ready = soon.go = false;
  soon.after = look_ms * rand () / RAND_MAX;
  pthread_t thread = start_thread (act_soon, NULL);
  while (!soon.ready)
    {
    }
  soon.go = true;
  int res = poll (crowd, CROWD + 1, timeout);
  CHECK (ends (thread, 20000));
  return res;
}

/* Return whether this is a possible result for a descriptor that is ready all
   the time, but replaced just now.  On Cygwin, it can be missing if others are
   ready. */
static bool
ready_or_missing (const struct pollfd *p)
{
#ifdef __CYGWIN__
  return p->revents == POLLIN || p->revents == 0;
#else
  return p->revents == POLLIN;
#endif
}

TEST (replaced_ready, 30, "poll() finds what is ready while a file is replaced")
{
  int fd = ready_pipe (), new = ready_pipe ();
  make_crowd ();
  crowd[0].fd = ready_pipe ();
  crowd[CROWD] = (struct pollfd) { fd, POLLIN, 0 };
  double end = now () + 1000;
  while (now () < end)
    {
      CHECK (poll_and (replace, new, fd, 0) > 0);
      CHECK (crowd[0].revents == POLLIN && ready_or_missing (&crowd[CROWD]));
    }
}

FIX (closed_after_look, 30, "poll() reports POLLNVAL for a closed descriptor")
{
  make_crowd ();
  int pipe = ready_pipe (), closed = 0;
  while (closed < 20)
    {
      int fd = dup (pipe);	/* The highest one */
      CHECK (fd > crowd[CROWD - 1].fd);
      crowd[CROWD] = (struct pollfd) { fd, POLLIN, 0 };
      CHECK (poll_and (close_fd, fd, 0, 0) == 1);
      CHECK (crowd[CROWD].revents == POLLIN
	     || crowd[CROWD].revents == POLLNVAL);
      closed += crowd[CROWD].revents == POLLNVAL;
    }
}

RARE (replaced_in_look, 30, "It waits again if the new file isn't ready")
{
  enum { MS = 100 };
  int fd = idle_pipe (), idle = idle_pipe (), sockets[2];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
  /* Always readable, as there is only the end of the file */
  CHECK (shutdown (sockets[0], SHUT_RD) == 0);
  make_crowd ();
  crowd[CROWD] = (struct pollfd) { fd, POLLIN, 0 };
  int busy = 0;
  double end = now () + 3000;
  while (now () < end)
    {
      replace (sockets[0], fd);
      double cpu = cpu_ms (), begin = now ();
      int res = poll_and (replace, idle, fd, MS);
      if (res == 0)
	{
	  CHECK (took (begin, MS));
	  /* A machine with much else to do can look busy, too, now and then. */
	  busy += cpu_ms () - cpu > (now () - begin) * 3 / 4;
	  CHECK (busy < 8);
	}
      else
	{
	  /* It was too early.  Cygwin only sets POLLHUP for such a socket. */
	  CHECK (res == 1 && crowd[CROWD].revents & (POLLIN | POLLHUP));
	}
    }
}

/* Two files which a thread puts in place of each other, until it should stop */
static struct
{
  int fd, files[2];
  volatile bool stop;
} swap;

static void *
keep_swapping (void *unused UNUSED)
{
  for (int i = 0; !swap.stop; i = !i)
    {
      replace (swap.files[i], swap.fd);
    }
  return NULL;
}

RARE (swapped, 30, "The timeout ends even if files are replaced all the time")
{
  /* Several, so that one of them is always running */
  enum { THREADS = 3 };
  pthread_t threads[THREADS];
  swap.files[0] = idle_pipe ();
  swap.files[1] = idle_pipe ();
  swap.fd = dup (swap.files[0]);
  make_crowd ();
  crowd[CROWD] = (struct pollfd) { swap.fd, POLLIN, 0 };
  for (int i = 0; i < THREADS; i++)
    {
      threads[i] = start_thread (keep_swapping, NULL);
    }
  for (int i = 0; i < 40; i++)
    {
      CHECK (poll (crowd, CROWD + 1, i % 2 * 20) >= 0);
    }
  swap.stop = true;
  for (int i = 0; i < THREADS; i++)
    {
      CHECK (ends (threads[i], 20000));
    }
}

/* Look at two descriptors again and again, while the second one is replaced. */
static void
check_while_swapped (int first, int second, bool ready)
{
  double end = now () + 2000;
  struct pollfd p[2] = { { ready_pipe (), POLLIN, 0 } };
  swap.files[0] = first;
  swap.files[1] = second;
  swap.fd = dup (first);
  p[1] = (struct pollfd) { swap.fd, POLLIN, 0 };
  pthread_t thread = start_thread (keep_swapping, NULL);
  while (now () < end)
    {
      CHECK (poll (p, 2, 0) > 0 && p[0].revents == POLLIN);
      CHECK (ready ? ready_or_missing (&p[1]) : p[1].revents == 0);
    }
  swap.stop = true;
  CHECK (ends (thread, 20000));
}

RARE (ready_while_swapped, 30, "They tell what is ready meanwhile")
{
  check_while_swapped (open ("/dev/null", O_RDWR), open ("/dev/zero", O_RDWR),
		       true);
}

RARE (idle_while_swapped, 30, "An idle pipe isn't ready or hung up meanwhile")
{
  check_while_swapped (idle_pipe (), idle_pipe (), false);
}

/* What several threads use, and others close and open again */
static struct
{
  int fd, file;
  volatile bool stop;
} shared;

static void *
keep_closing (void *unused UNUSED)
{
  unsigned int seed = (uintptr_t) pthread_self ();
  while (!shared.stop)
    {
      CHECK (dup2 (shared.file, shared.fd) == shared.fd || errno == EBUSY);
      spin_ms (rand_r (&seed) % 100 / 1e3);
      CHECK (close (shared.fd) == 0 || errno == EBADF);
      spin_ms (rand_r (&seed) % 100 / 1e3);
    }
  return NULL;
}

static void *
keep_polling (void *unused UNUSED)
{
  fd_set set;
  while (!shared.stop)
    {
      struct pollfd p = { shared.fd, POLLIN | POLLOUT, 0 };
      struct timeval none = { 0, 0 };
      /* poll() doesn't fail if the descriptor is closed, but select() does. */
      CHECK (poll (&p, 1, 0) >= 0);
      CHECK (poll (&p, 1, 1) >= 0);
      FD_ZERO (&set);
      FD_SET (shared.fd, &set);
      CHECK (select (shared.fd + 1, &set, NULL, NULL, &none) >= 0
	     || errno == EBADF);
    }
  return NULL;
}

RARE (closed_all_the_time, 60, "Files can be closed while threads poll them")
{
  enum { POLLING = 3, CLOSING = 2, MS = 700 };
  make_kinds ();
  for (int i = 0; i < KINDS; i++)
    {
      pthread_t threads[POLLING + CLOSING];
      shared.fd = 200;
      shared.file = kinds[i];
      shared.stop = false;
      for (int j = 0; j < POLLING + CLOSING; j++)
	{
	  threads[j] = start_thread (j < POLLING ? keep_polling : keep_closing,
				     NULL);
	}
      sleep_ms (MS);
      shared.stop = true;
      for (int j = 0; j < POLLING + CLOSING; j++)
	{
	  CHECK (ends (threads[j], 10000));
	}
      /* The original still works. */
      make_readable (i, 0);
      CHECK (readable (kinds[i], 20000));
      close (shared.fd);
    }
}

TEST (fork_meanwhile, 30, "A child can use poll() if a thread did so in fork()")
{
  pthread_t thread;
  shared.fd = idle_pipe ();
  thread = start_thread (keep_polling, NULL);
  for (int i = 0; i < 20; i++)
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  CHECK (poll_one (shared.fd, POLLIN, 1) == 0);
	  CHECK (close (shared.fd) == 0);
	  CHECK (poll_one (shared.fd, POLLIN, -1) == POLLNVAL);
	  _exit (0);
	}
      CHECK (succeeds (pid));
    }
  shared.stop = true;
  CHECK (ends (thread, 20000));
}
