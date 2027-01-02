/* pty.c: test pseudo terminals.  native.c tests Windows programs in them. */

#include "terminal.h"
#ifdef __CYGWIN__
#include <io.h>
#endif

/* Long output consists of these bytes, so that the reader notices if some are
   missing.  They are printable, and their period is a prime number. */
static char
byte_at (size_t position)
{
  return ' ' + position % 89;
}

/* Read up to size bytes, check that they are those at this position, and return
   how many it were. */
static size_t
read_some_bytes (int fd, size_t position, size_t size)
{
  static char buffer[65536];
  ssize_t n = read (fd, buffer, size < sizeof buffer ? size : sizeof buffer);
  CHECK (n > 0);
  for (ssize_t i = 0; i < n; i++)
    {
      CHECK (buffer[i] == byte_at (position + i));
    }
  return n;
}

/* Read size bytes, and check that they are those at this position. */
static void
read_bytes (int fd, size_t position, size_t size)
{
  size_t end = position + size;
  while (position < end)
    {
      CHECK (readable (fd, 10000));
      position += read_some_bytes (fd, position, end - position);
    }
}

/* Write the bytes at this position, and return the result of write(). */
static ssize_t
write_bytes (int fd, size_t position, size_t size)
{
  static char buffer[65536];
  CHECK (size <= sizeof buffer);
  for (size_t i = 0; i < size; i++)
    {
      buffer[i] = byte_at (position + i);
    }
  return write (fd, buffer, size);
}

/* Write to the terminal until it hangs up. */
static void
flood (void)
{
  ssize_t n;
  make_raw ();
  for (size_t position = 0; ; position += n)
    {
      n = write_bytes (slave, position, 8192);
      if (n <= 0)
	{
	  pause ();	/* SIGHUP comes soon. */
	}
    }
}

/* Use the terminal, which must be raw and empty. */
static void
use_terminal (void *unused UNUSED)
{
  type ("in");
  check_read (slave, "in");
  CHECK (write (slave, "out", 3) == 3);
  check_read (master, "out");
}

/* Can another process use the terminal?  If this one didn't release a lock,
   that waits forever. */
static bool
others_can_use_terminal (void)
{
  return succeeds (start_child (use_terminal, NULL));
}

static void *
flood_in_thread (void *unused UNUSED)
{
  flood ();
  return NULL;
}

static void *
repeat_keys (void *unused UNUSED)
{
  char key;
  while (read (slave, &key, 1) == 1)
    {
      CHECK (write (slave, &key, 1) == 1);
    }
  return NULL;
}

/* Let a thread of this process use the terminal. */
static void
start_user (void *flood)
{
  start_thread (flood ? flood_in_thread : repeat_keys, NULL);
  for (;;)
    {
      pause ();
    }
}

static void
stop_process (pid_t pid)
{
  int status;
  CHECK (kill (pid, SIGSTOP) == 0);
  CHECK (waitpid (pid, &status, WUNTRACED) == pid && WIFSTOPPED (status));
}

/* ---- Speed ---- */

static int
compare_doubles (const void *a, const void *b)
{
  double x = *(const double *) a, y = *(const double *) b;
  return (x > y) - (x < y);
}

/* Return a value that this part of the values is below.  Don't use the average,
   because a busy machine makes some values much larger. */
static double
quantile (double *values, int count, double part)
{
  qsort (values, count, sizeof *values, compare_doubles);
  return values[(int) (count * part)];
}

static volatile double pressed;

/* On Cygwin, sleep_ms() ends at a tick of the system timer.  If poll() only
   looked at the next one, it would notice the key as late as possible. */
static void *
press_key (void *unused UNUSED)
{
  sleep_ms (30);
  pressed = now ();
  type ("k");
  return NULL;
}

FIX (slave_notices_keys, 60, "poll() on a slave notices a key at once")
{
  enum { COUNT = 31 };
  double late[COUNT];

  open_raw_pty ();
  for (int i = 0; i < COUNT; i++)
    {
      pthread_t thread = start_thread (press_key, NULL);
      CHECK (readable (slave, 5000));
      late[i] = now ();
      CHECK (ends (thread, 5000));
      late[i] -= pressed;
      check_read (slave, "k");
    }
  /* If it only looks from time to time, it still notices many keys at once. */
  CHECK_SPEED (quantile (late, COUNT, 0.75) < 5);
}

/* Reply to each key with the time of the reply, 3 ms later. */
static void
reply_later (void)
{
  char c;
  make_raw ();
  CHECK (write (1, "+", 1) == 1);
  while (read (0, &c, 1) == 1)
    {
      spin_ms (3);
      double time = now ();
      CHECK (write (1, &time, sizeof time) == sizeof time);
    }
}

FIX (master_notices_output, 60, "poll() on a master notices output soon")
{
  enum { COUNT = 31 };
  double late[COUNT];

  start_on_pty (reply_later);
  check_read (master, "+");
  for (int i = 0; i < COUNT; i++)
    {
      double replied;
      sleep_ms (rand () % 16);
      type ("k");
      CHECK (readable (master, 5000));
      late[i] = now ();
      CHECK (read (master, &replied, sizeof replied) == sizeof replied);
      late[i] -= replied;
    }
  CHECK_SPEED (quantile (late, COUNT, 0.5) < 4);
}

FIX (output_is_fast, 60, "output goes through a pty at more than 15 MB/s")
{
  enum { SIZE = 4000000 };
  double speed = 0;

  start_on_pty (flood);
  /* Try it more than once, because the machine might be busy. */
  for (int i = 0; i < 8 && speed < 15; i++)
    {
      double begin = now ();
      read_bytes (master, (size_t) i * SIZE, SIZE);
      speed = SIZE / (now () - begin) / 1e3;
    }
  CHECK_SPEED (speed >= 15);
}

FIX (reads_much_at_once, 10, "read() on a master returns much at once")
{
  int available;

  open_raw_pty ();
  CHECK (write_bytes (slave, 0, 4000) == 4000);
  do
    {
      CHECK (ioctl (master, TIOCINQ, &available) == 0);
    }
  while (available < 4000);
  char buffer[5000];
  CHECK (read (master, buffer, sizeof buffer) == 4000);
}

/* Return how often the threads of this process have stopped running so far. */
static long
count_waits (void)
{
#ifdef __CYGWIN__
  static char buffer[4 << 20];
  char *next = buffer;
  SYSTEM_PROCESS_INFORMATION *p;
  long count = 0;

  CHECK (NtQuerySystemInformation (SystemProcessInformation, buffer,
				   sizeof buffer, NULL) == 0);
  do
    {
      p = (SYSTEM_PROCESS_INFORMATION *) next;
      next += p->NextEntryOffset;
    }
  while ((uintptr_t) p->UniqueProcessId != GetCurrentProcessId ()
	 && p->NextEntryOffset);
  SYSTEM_THREAD_INFORMATION *threads = (SYSTEM_THREAD_INFORMATION *) (p + 1);
  for (ULONG i = 0; i < p->NumberOfThreads; i++)
    {
      count += threads[i].Reserved3;	/* context switches */
    }
  return count;
#else
  struct rusage usage;
  CHECK (getrusage (RUSAGE_SELF, &usage) == 0);
  return usage.ru_nvcsw;
#endif
}

FIX (idle_slave, 30, "a program that waits for a key rarely wakes up")
{
  long count = LONG_MAX;
  open_raw_pty ();
  /* Try it more than once, because a busy machine also interrupts threads. */
  for (int i = 0; i < 8 && count >= 80; i++)
    {
      long before = count_waits ();
      CHECK (!readable (slave, 2000));
      count = count_waits () - before;
    }
  CHECK (count < 80);
}

TEST (idle_master, 60, "a terminal that waits for output wakes up rarely, too")
{
  long count = LONG_MAX;
  open_raw_pty ();
  for (int i = 0; i < 20 && count >= 55; i++)
    {
      long before = count_waits ();
      CHECK (!readable (master, 360));
      count = count_waits () - before;
    }
  /* Cygwin looks each 1 or 2 ms at first, but only for 24 ms. */
  CHECK (count < 55);
}

/* ---- Closing the master ---- */

FIX (close_during_flood, 10, "a terminal can close during a flood of output")
{
  pid_t writer = start_on_pty (flood);
  read_bytes (master, 0, 100000);
  sleep_ms (200);	/* until the pty is full */
  CHECK (close (master) == 0);
  CHECK (ended_by (writer, SIGHUP));
}

/* Be a terminal which doesn't read a flood of output.  Everything that it
   starts keeps the pipe open. */
static void
be_stuck_terminal (void *pipe_end)
{
  start_on_pty (flood);
  read_bytes (master, 0, 1000);
  CHECK (write (*(int *) pipe_end, "+", 1) == 1);
  pause ();
}

FIX (kill_during_flood, 10, "SIGKILL ends a terminal during a flood of output")
{
  int fds[2];
  char c;

  CHECK (pipe (fds) == 0);
  pid_t terminal = start_child (be_stuck_terminal, &fds[1]);
  CHECK (close (fds[1]) == 0);
  check_read (fds[0], "+");
  sleep_ms (200);
  CHECK (kill (terminal, SIGKILL) == 0);
  CHECK (ended_by (terminal, SIGKILL));
  CHECK (read (fds[0], &c, 1) == 0);	/* The writer has ended, too. */
}

/* Write lines, which Ctrl+S can stop. */
static void
write_lines (void)
{
  for (;;)
    {
      CHECK (write (1, "line\n", 5) == 5);
      sleep_ms (1);
    }
}

FIX (close_after_ctrl_s, 10, "a terminal can close after Ctrl+S")
{
  static char buffer[65536];
  pid_t writer = start_on_pty (write_lines);

  check_read (master, "line");
  type ("\023");
  while (readable (master, 300))
    {
      CHECK (read (master, buffer, sizeof buffer) > 0);
    }
  CHECK (close (master) == 0);
  CHECK (ended_by (writer, SIGHUP));
}

/* Write 16 MB with one call. */
static void
write_16_mb (void)
{
  size_t size = 16 << 20;
  char *data = malloc (size);
  CHECK (data);
  memset (data, 'x', size);
  make_raw ();
  while (write (1, data, size) > 0)
    {
    }
  pause ();
}

/* It takes less than 1 s.  If close() discarded only 4 KB per ms, it would take
   more than 4 s. */
FIX (close_during_long_write, 120, "output is discarded fast after a close")
{
  double took = 1e9;
  /* Try it more than once, because the machine might be busy. */
  for (int i = 0; i < 3 && took > 3500; i++)
    {
      pid_t writer = start_on_pty (write_16_mb);
      check_read (master, "x");
      double begin = now ();
      CHECK (close (master) == 0);
      CHECK (ended_by (writer, SIGHUP));
      took = now () - begin;
    }
  CHECK_SPEED (took <= 3500);
}

static void
close_later (void *ms)
{
  sleep_ms (200 + *(int *) ms);
  CHECK (close (master) == 0);
}

FIX (close_in_two_processes, 15,
     "a terminal can close if two processes have the master open")
{
  for (int ms = 0; ms <= 100; ms += 50)
    {
      pid_t writer = start_on_pty (flood);
      read_bytes (master, 0, 1000);
      pid_t other = start_child (close_later, &ms);
      sleep_ms (200);
      CHECK (close (master) == 0);
      CHECK (succeeds (other));
      CHECK (ended_by (writer, SIGHUP));
    }
}

static void
do_nothing (void *unused UNUSED)
{
}

static volatile bool finished;

/* Keep starting processes, which close the master at once. */
static void *
keep_forking (void *unused UNUSED)
{
  for (int count = 0; !finished; count++)
    {
      start_child (do_nothing, NULL);
      CHECK (count < 30 || wait (NULL) > 0);
    }
  return NULL;
}

/* close() discards output only if nobody else could read it.  To find that out,
   it counts the handles of all processes, which may change meanwhile. */
TEST (close_loses_no_output, 20,
      "output isn't lost if other processes close the master")
{
  enum { SIZE = 10000 };
  double end = now () + 3000;
  pid_t writer = start_on_pty (flood);
  pthread_t thread = start_thread (keep_forking, NULL);

  for (size_t position = 0; now () < end; position += SIZE)
    {
      read_bytes (master, position, SIZE);
      sleep_ms (1);	/* Let the pty be full most of the time. */
    }
  finished = true;
  CHECK (kill (writer, SIGKILL) == 0);
  CHECK (ends (thread, 10000));
}

/* ---- Full pipes and stopped output ---- */

/* Write to the nonblocking descriptor fd until poll() says that it is full.
   Return how many bytes that took. */
static size_t
fill (int fd)
{
  size_t size = 0;
  set_nonblocking (fd, true);
  do
    {
      ssize_t n;
      while ((n = write_bytes (fd, size, 30000)) > 0)
	{
	  size += n;
	}
      CHECK (n == -1 && errno == EAGAIN);
    }
  while (writable (fd, 100));
  return size;
}

/* Fill the pty through the descriptor in, and read all of that from out. */
static void
fill_and_empty (int in, int out)
{
  size_t size = fill (in);
  read_bytes (out, 0, size);
  CHECK (!readable (out, 100));
  CHECK (writable (in, 5000));
}

FIX (full_slave, 10, "a nonblocking write() to a full slave fails")
{
  open_raw_pty ();
  fill_and_empty (slave, master);
}

FIX (full_cooked_slave, 10, "a slave can also be full if it isn't raw")
{
  open_pty ();
  fill_and_empty (slave, master);
}

FIX (full_master, 10, "a nonblocking write() to a full master fails")
{
  open_raw_pty ();
  fill_and_empty (master, slave);
}

struct reader
{
  int fd;
  size_t size;
};

static void *
read_slowly (void *arg)
{
  struct reader *reader = arg;
  for (size_t position = 0; position < reader->size; position += 10000)
    {
      read_bytes (reader->fd, position, 10000);
      sleep_ms (1);
    }
  return NULL;
}

/* Write to in when poll() says so, while a thread reads from out. */
static void
write_after_poll (int in, int out)
{
  enum { SIZE = 300000 };
  struct reader reader = { out, SIZE };
  pthread_t thread = start_thread (read_slowly, &reader);

  set_nonblocking (in, true);
  for (size_t position = 0; position < SIZE; )
    {
      size_t size = SIZE - position < 30000 ? SIZE - position : 30000;
      CHECK (writable (in, 10000));
      ssize_t n = write_bytes (in, position, size);
      CHECK (n > 0);
      position += n;
    }
  CHECK (ends (thread, 30000));
}

TEST (slave_is_writable, 20, "write() to a slave works if poll() says so")
{
  open_raw_pty ();
  write_after_poll (slave, master);
}

FIX (master_is_writable, 20, "write() to a master works if poll() says so")
{
  open_raw_pty ();
  write_after_poll (master, slave);
}

/* Fill the terminal, except for one byte, and let it turn \n into \r\n. */
static size_t
leave_one_byte (void)
{
  struct termios t;
  char c;

  open_raw_pty ();
  size_t size = fill (slave);
  CHECK (read (master, &c, 1) == 1);
  CHECK (tcgetattr (slave, &t) == 0);
  t.c_oflag |= OPOST | ONLCR;
  CHECK (tcsetattr (slave, TCSANOW, &t) == 0);
  return size - 1;
}

FIX (newline_does_not_fit, 10,
     "a nonblocking write() of a newline fails if only one byte fits")
{
  size_t size = leave_one_byte ();
  ssize_t n = write (slave, "\n", 1);
  CHECK (n == 1 || (n == -1 && errno == EAGAIN));
  read_bytes (master, 1, size);
  if (n == 1)
    {
      check_read (master, "\r\n");
    }
  CHECK (!readable (master, 100));
}

static void
write_x (void *unused UNUSED)
{
  CHECK (write (slave, "x", 1) == 1);
}

#ifdef __CYGWIN__
static void
write_newline (void *unused UNUSED)
{
  CHECK (write (slave, "\n", 1) == 1);
}

/* On Linux, a pty has no fixed size, so that the newline fits. */
FIX (newline_waits_for_space, 10,
     "a write() of a newline that waits can be killed")
{
  leave_one_byte ();
  set_nonblocking (slave, false);
  pid_t pid = start_child (write_newline, NULL);
  sleep_ms (300);
  CHECK (waitpid (pid, NULL, WNOHANG) == 0);
  CHECK (kill (pid, SIGTERM) == 0);
  CHECK (ended_by (pid, SIGTERM));
}
#endif

static void
press_ctrl_s (void)
{
  type ("\023");
}

static void
press_ctrl_q (void)
{
  type ("\021");
}

static void
stop_output (void)
{
  CHECK (tcflow (slave, TCOOFF) == 0);
}

static void
start_output (void)
{
  CHECK (tcflow (slave, TCOON) == 0);
}

/* Check what happens between calls of stop() and start(). */
static void
stop_and_start (void (*stop) (void), void (*start) (void))
{
  open_pty ();
  stop ();
  while (writable (slave, 0))	/* On Linux, it takes a moment. */
    {
    }
  set_nonblocking (slave, true);
  CHECK (write (slave, "x", 1) == -1 && errno == EAGAIN);
  set_nonblocking (slave, false);
  pid_t pid = start_child (write_x, NULL);
  CHECK (!readable (master, 300));
  start ();
  check_read (master, "x");
  CHECK (succeeds (pid));
  CHECK (writable (slave, 5000));
}

FIX (ctrl_s, 10, "poll() and write() know that Ctrl+S has stopped output")
{
  stop_and_start (press_ctrl_s, press_ctrl_q);
}

FIX (tcflow_stops_output, 10, "poll() and write() know what tcflow() has done")
{
  stop_and_start (stop_output, start_output);
}

/* ---- Leaving read() ---- */

static void
type_k (int signal UNUSED)
{
  type ("k");
}

TEST (signal_restarts_read, 10, "read() goes on after a signal with SA_RESTART")
{
  open_raw_pty ();
  set_alarm (type_k, SA_RESTART, 100, 0);
  char c;
  CHECK (read (slave, &c, 1) == 1 && c == 'k');
}

TEST (signal_interrupts_read, 10, "a signal without SA_RESTART ends read()")
{
  char c;
  open_raw_pty ();
  set_alarm (count_signal, 0, 100, 100);
  CHECK (read (slave, &c, 1) == -1 && errno == EINTR);
  CHECK (signals > 0);
  alarm (0);
  CHECK (others_can_use_terminal ());
}

static pid_t forked;

/* Let both processes go on with read(). */
static void
fork_and_type (int signal UNUSED)
{
  forked = fork ();
  CHECK (forked >= 0);
  if (forked > 0)
    {
      type ("kk");
    }
}

FIX (fork_during_read, 10, "a signal handler can fork during read()")
{
  char c;
  open_raw_pty ();
  set_alarm (fork_and_type, SA_RESTART, 100, 0);
  CHECK (read (slave, &c, 1) == 1 && c == 'k');
  if (forked == 0)
    {
      _exit (0);
    }
  CHECK (succeeds (forked));
  CHECK (others_can_use_terminal ());
}

#ifdef __CYGWIN__
/* On Linux, read() waits for the whole time again after each signal. */
TEST (vtime_with_signals, 10, "signals don't extend the time in VTIME")
{
  struct termios t;
  char c;

  open_raw_pty ();
  CHECK (tcgetattr (slave, &t) == 0);
  t.c_cc[VMIN] = 0;
  t.c_cc[VTIME] = 5;
  CHECK (tcsetattr (slave, TCSANOW, &t) == 0);
  set_alarm (count_signal, SA_RESTART, 50, 50);
  double begin = now ();
  CHECK (read (slave, &c, 1) <= 0);
  CHECK (now () - begin >= 480);
  CHECK (signals > 3);
}

/* Return whether Cygwin thinks that this process waits for the terminal. */
static bool
is_waiting (void)
{
  struct external_pinfo *p =
    (struct external_pinfo *) cygwin_internal (CW_GETPINFO, getpid ());
  CHECK (p);
  return p->process_state & (PID_TTYIN | PID_TTYOU);
}
#endif

FIX (longjmp_out_of_read, 10, "a signal handler can leave read()")
{
  volatile int count = 0;
  open_raw_pty ();
  while (sigsetjmp (jump_target, 1), count++ < 50)
    {
      char c;
      set_alarm (jump, 0, 5, 0);
      CHECK (read (slave, &c, 1) == 0);	/* It never returns. */
    }
#ifdef __CYGWIN__
  CHECK (!is_waiting ());
#endif
  CHECK (others_can_use_terminal ());
}

TEST (cancel_during_read, 10, "a thread can be cancelled in read()")
{
  open_raw_pty ();
  cancel_read ();
  CHECK (others_can_use_terminal ());
}

FIX (cancel_while_stopped, 10,
     "a thread can be cancelled in read() while input is stopped")
{
  open_raw_pty ();
  CHECK (tcflow (slave, TCIOFF) == 0);
  cancel_read ();
  CHECK (tcflow (slave, TCION) == 0);
}

#ifdef __CYGWIN__
/* On Linux, tcflow() only tells the terminal to stop. */
FIX (signal_while_stopped, 10, "a signal ends read() while input is stopped")
{
  char c;
  open_raw_pty ();
  CHECK (tcflow (slave, TCIOFF) == 0);
  type ("k");
  CHECK (tcflow (slave, TCION) == 0);
  read_key (NULL);
  CHECK (tcflow (slave, TCIOFF) == 0);
  type ("k");
  set_alarm (count_signal, 0, 100, 100);
  CHECK (read (slave, &c, 1) == -1 && errno == EINTR);
  alarm (0);
  CHECK (tcflow (slave, TCION) == 0);
  read_key (NULL);
}

/* Lock the terminal's input, then send a signal to the parent. */
static void
lock_input_and_signal (void *unused UNUSED)
{
  HANDLE mutex = open_shared (NtOpenMutant, "cygtty.input.mutex",
			      pty_number (master));
  CHECK (mutex);
  sleep_ms (200);
  CHECK (WaitForSingleObject (mutex, INFINITE) == WAIT_OBJECT_0);
  CHECK (kill (getppid (), SIGUSR1) == 0);
  pause ();
}

FIX (signal_while_locked, 10,
     "a signal ends read() and poll() while another process locks the input")
{
  char c;
  struct pollfd p = { .events = POLLIN };

  open_raw_pty ();
  p.fd = slave;
  handle_signal (SIGUSR1, count_signal, 0);
  pid_t pid = start_child (lock_input_and_signal, NULL);
  CHECK (read (slave, &c, 1) == -1 && errno == EINTR);
  CHECK (kill (pid, SIGKILL) == 0);
  CHECK (ended_by (pid, SIGKILL));

  start_child (lock_input_and_signal, NULL);
  CHECK (poll (&p, 1, -1) == -1 && errno == EINTR);
}
#endif

/* ---- Leaving write() ---- */

/* Open a pty on which write() waits until start_output(). */
static void
open_stopped_pty (void)
{
  open_raw_pty ();
  stop_output ();
}

/* Does the output work again, for others, too? */
static void
check_output (void)
{
  start_output ();
  CHECK (others_can_use_terminal ());
}

static void
start_output_later (int signal UNUSED)
{
  if (++signals == 3)
    {
      start_output ();
    }
}

TEST (signal_restarts_write, 10,
      "write() goes on after a signal with SA_RESTART")
{
  open_stopped_pty ();
  set_alarm (start_output_later, SA_RESTART, 100, 50);
  CHECK (write (slave, "x", 1) == 1);
  check_read (master, "x");
}

FIX (signal_interrupts_write, 10, "a signal without SA_RESTART ends write()")
{
  static char text[1 << 20];
  for (size_t i = 0; i < sizeof text; i++)
    {
      text[i] = byte_at (i);
    }
  open_stopped_pty ();
  set_alarm (count_signal, 0, 100, 100);
  CHECK (write (slave, text, sizeof text) == -1 && errno == EINTR);
  CHECK (signals > 0);

  /* Now a part of it fits.  Then SA_RESTART makes no difference. */
  start_output ();
  for (int i = 0; i < 2; i++)
    {
      set_alarm (count_signal, i ? SA_RESTART : 0, 100, 100);
      ssize_t size = write (slave, text, sizeof text);
      CHECK (size > 0 && size < (ssize_t) sizeof text);
      stop_alarm ();
      read_bytes (master, 0, size);
    }
  check_output ();
}

FIX (longjmp_out_of_write, 10, "a signal handler can leave write()")
{
  volatile int count = 0;
  open_stopped_pty ();
  while (sigsetjmp (jump_target, 1), count++ < 50)
    {
      set_alarm (jump, 0, 5, 0);
      write (slave, "x", 1);
      CHECK (!"write() returned");
    }
#ifdef __CYGWIN__
  CHECK (!is_waiting ());
#endif
  check_output ();
}

/* Let both processes go on with write(). */
static void
fork_and_start_output (int signal UNUSED)
{
  forked = fork ();
  CHECK (forked >= 0);
  if (forked > 0)
    {
      start_output ();
    }
}

TEST (fork_during_write, 10, "a signal handler can fork during write()")
{
  open_stopped_pty ();
  set_alarm (fork_and_start_output, SA_RESTART, 100, 0);
  CHECK (write (slave, "x", 1) == 1);
  if (forked == 0)
    {
      _exit (0);
    }
  CHECK (succeeds (forked));
  check_read (master, "xx");
  check_output ();
}

static void *
write_in_thread (void *unused UNUSED)
{
  write_x (NULL);
  return NULL;
}

FIX (cancel_during_write, 10, "a thread can be cancelled in write()")
{
  open_stopped_pty ();
  pthread_t thread = start_thread (write_in_thread, NULL);
  sleep_ms (200);
  CHECK (pthread_cancel (thread) == 0);
  CHECK (ends (thread, 10000));
  check_output ();
}

FIX (stop_during_write, 10,
     "a process that SIGSTOP stops during write() doesn't block others")
{
  open_stopped_pty ();
  pid_t pid = start_child (write_x, NULL);
  sleep_ms (200);
  stop_process (pid);
  check_output ();
  CHECK (kill (pid, SIGCONT) == 0);
  check_read (master, "x");
  CHECK (succeeds (pid));
}

FIX (nonblocking_during_write, 10,
     "a nonblocking write() doesn't wait for that of another process")
{
  open_stopped_pty ();
  int fd = open (ttyname (slave), O_RDWR | O_NOCTTY | O_NONBLOCK);
  CHECK (fd >= 0);
  pid_t pid = start_child (write_x, NULL);
  sleep_ms (200);
  CHECK (write (fd, "y", 1) == -1 && errno == EAGAIN);
  start_output ();
  check_read (master, "x");
  CHECK (succeeds (pid));
}

FIX (use_during_write, 10,
     "the terminal is usable while another process waits in write()")
{
  struct termios t;
  struct winsize size = { .ws_row = 33, .ws_col = 44 }, result;
  open_stopped_pty ();
  pid_t pid = start_child (write_x, NULL);
  sleep_ms (200);
  CHECK (open (ttyname (slave), O_RDWR | O_NOCTTY) >= 0);
  CHECK (tcgetattr (slave, &t) == 0);
  CHECK (tcsetattr (slave, TCSANOW, &t) == 0);
  CHECK (ioctl (slave, TIOCSWINSZ, &size) == 0);
  CHECK (ioctl (slave, TIOCGWINSZ, &result) == 0);
  CHECK (result.ws_row == 33 && result.ws_col == 44);
  start_output ();
  check_read (master, "x");
  CHECK (succeeds (pid));
}

static void
close_master (void *unused UNUSED)
{
  CHECK (close (master) == 0);
}

/* A program such as tmux closes the masters in each process that it starts. */
FIX (close_copy_during_write, 10,
     "a copy of a master can be closed while a process waits in write()")
{
  open_stopped_pty ();
  pid_t pid = start_child (write_x, NULL);
  sleep_ms (200);
  CHECK (succeeds (start_child (close_master, NULL)));
  start_output ();
  check_read (master, "x");
  CHECK (succeeds (pid));
}

FIX (stopped_writer, 30, "a stopped thread doesn't keep others from writing")
{
  size_t position = 0;
  open_raw_pty ();
  pid_t pid = start_child (start_user, "flood");
  sleep_ms (300);
  stop_process (pid);
  while (readable (master, 200))
    {
      position += read_some_bytes (master, position, 65536);
    }
  CHECK (others_can_use_terminal ());
  CHECK (kill (pid, SIGCONT) == 0);
  read_bytes (master, position, 1000000);
}

TEST (stopped_reader, 20, "a stopped thread doesn't read what others get")
{
  open_raw_pty ();
  pid_t pid = start_child (start_user, NULL);
  for (int i = 0; i < 3; i++)
    {
      type ("k");
      check_read (master, "k");
      stop_process (pid);
      sleep_ms (100);
      CHECK (others_can_use_terminal ());
      CHECK (kill (pid, SIGCONT) == 0);
    }
}

static void
write_letters (void *letter)
{
  static char text[300000];
  memset (text, *(char *) letter, sizeof text);
  CHECK (write (slave, text, sizeof text) == sizeof text);
}

TEST (writes_do_not_mix, 20, "what two processes write at once isn't mixed")
{
  static char text[65536];
  char last = 0;
  int changes = 0;
  open_raw_pty ();
  pid_t a = start_child (write_letters, "a");
  pid_t b = start_child (write_letters, "b");
  for (size_t left = 600000; left > 0; )
    {
      ssize_t size = read (master, text, sizeof text);
      CHECK (size > 0);
      left -= size;
      for (ssize_t i = 0; i < size; i++)
	{
	  changes += text[i] != last;
	  last = text[i];
	}
    }
  CHECK (changes == 2);
  CHECK (succeeds (a) && succeeds (b));
}

/* ---- The line that is being edited ---- */

enum { LINES = 4000, LINE_LENGTH = 64 };

static void
read_lines (void *unused UNUSED)
{
  char line[100];
  sleep_ms (300);	/* Until then, the input gets full. */
  for (int i = 0; i < LINES; i++)
    {
      CHECK (read (slave, line, sizeof line) == LINE_LENGTH);
      CHECK (atoi (line) == i);
    }
}

static void *
write_lines_at_once (void *unused UNUSED)
{
  static char lines[LINES * LINE_LENGTH + 1];
  for (int i = 0; i < LINES; i++)
    {
      sprintf (lines + i * LINE_LENGTH, "%0*d\n", LINE_LENGTH - 1, i);
    }
  type (lines);
  return NULL;
}

/* Paste more lines than fit into the input of a program that reads slowly. */
static void
paste_lines (void)
{
  pid_t pid = start_child (read_lines, NULL);
  CHECK (ends (start_thread (write_lines_at_once, NULL), 20000));
  CHECK (succeeds (pid));
}

FIX (paste, 30, "a large paste of lines arrives completely")
{
  struct termios t;
  open_pty ();
  CHECK (tcgetattr (slave, &t) == 0);
  t.c_lflag &= ~ECHO;
  CHECK (tcsetattr (slave, TCSANOW, &t) == 0);
  paste_lines ();
}

FIX (unread_echo, 30, "a terminal that doesn't read the echo can go on writing")
{
  open_pty ();
  paste_lines ();
}

FIX (nonblocking_paste, 20,
     "a nonblocking write() of lines stops when the input is full")
{
  static char text[200000];
  char line[100];
  size_t written = 0;
  open_pty ();
  set_nonblocking (master, true);
  memset (text, 'x', sizeof text);
  for (size_t i = 9; i < sizeof text; i += 10)
    {
      text[i] = '\n';
    }
  while (written < sizeof text)
    {
      ssize_t n = write (master, text + written, 1000);
      if (n < 0)
	{
	  CHECK (errno == EAGAIN);
	  break;
	}
      written += n;
    }
  CHECK (written < sizeof text);
  for (size_t i = 0; i < written / 10; i++)
    {
      CHECK (read (slave, line, sizeof line) == 10);
    }
  CHECK (!readable (slave, 100));
}

static void
drain (void *unused UNUSED)
{
  CHECK (tcdrain (slave) == 0);
}

FIX (drain_with_input, 10, "tcdrain() doesn't wait until input has been read")
{
  open_pty ();
  type ("typed\n");
  CHECK (readable (slave, 5000));
  CHECK (succeeds (start_child (drain, NULL)));
}

FIX (line_of_copies, 10, "the copies of a master edit the same line")
{
  open_pty ();
  type ("on");
  int copy = dup (master);
  CHECK (close (master) == 0);
  master = copy;
  type ("e\n");
  check_read (slave, "one\n");
}

/* ---- Invalid pointers ---- */

FIX (invalid_read, 10,
     "read() with an invalid pointer doesn't lock the terminal")
{
  open_raw_pty ();
  type ("k");
  CHECK (readable (slave, 5000));
  CHECK (read (slave, invalid, 1) == -1 && errno == EFAULT);
  tcflush (slave, TCIFLUSH);	/* Linux keeps the key. */
  CHECK (others_can_use_terminal ());
}

FIX (invalid_slave_write, 10,
     "write() to a slave with an invalid pointer doesn't lock the terminal")
{
  open_pty ();	/* not raw, so that the output is processed */
  CHECK (write (slave, invalid, 1) == -1 && errno == EFAULT);
  make_raw ();
  CHECK (others_can_use_terminal ());
}

FIX (invalid_master_write, 10,
     "write() to a master with an invalid pointer doesn't lock the terminal")
{
  open_raw_pty ();
  CHECK (write (master, invalid, 1) == -1 && errno == EFAULT);
  CHECK (others_can_use_terminal ());
}

/* ---- Threads that open and close ptys ---- */

static pthread_barrier_t barrier;

static void *
open_master (void *fd)
{
  pthread_barrier_wait (&barrier);
  *(int *) fd = posix_openpt (O_RDWR | O_NOCTTY);
  return NULL;
}

RARE (open_masters_in_threads, 15, "each posix_openpt() opens a new pty")
{
  CHECK (pthread_barrier_init (&barrier, NULL, 2) == 0);
  for (int i = 0; i < 100; i++)
    {
      int fds[2];
      char names[2][30];
      pthread_t threads[2];
      for (int j = 0; j < 2; j++)
	{
	  threads[j] = start_thread (open_master, &fds[j]);
	}
      for (int j = 0; j < 2; j++)
	{
	  CHECK (ends (threads[j], 10000));
	  CHECK (ptsname_r (fds[j], names[j], sizeof names[j]) == 0);
	}
      CHECK (strcmp (names[0], names[1]) != 0);
      CHECK (close (fds[0]) == 0 && close (fds[1]) == 0);
    }
}

static char slave_name[30];

static int
open_slave (void)
{
  return open (slave_name, O_RDWR | O_NOCTTY | O_NONBLOCK);
}

/* Remember the name of the slave, for open_slave(). */
static void
get_slave_name (void)
{
  CHECK (ttyname_r (slave, slave_name, sizeof slave_name) == 0);
}

static void *
write_much (void *unused UNUSED)
{
  write_bytes (slave, 0, 65536);
  write_bytes (slave, 65536, 65536);
  write_bytes (slave, 131072, 65536);
  pause ();
  return NULL;
}

/* Let a thread wait for space in write() while another one closes the slave.
   The thread doesn't end after that. */
FIX (close_during_write, 10,
     "others can use a terminal that was closed during write()")
{
  static char buffer[65536];

  open_raw_pty ();
  get_slave_name ();
  start_thread (write_much, NULL);
  read_bytes (master, 0, 1000);
  sleep_ms (200);
  CHECK (close (slave) == 0);
  slave = open_slave ();
  CHECK (slave >= 0);
  while (readable (master, 200))
    {
      CHECK (read (master, buffer, sizeof buffer) > 0);
    }
  CHECK (others_can_use_terminal ());
}

static int
open_new_master (void)
{
  return posix_openpt (O_RDWR | O_NOCTTY | O_NONBLOCK);
}

static volatile int shared;

/* Use the descriptor in all ways, whatever it is just then. */
static void *
use_shared (void *unused UNUSED)
{
  while (!finished)
    {
      char c[64];
      struct termios t;
      struct pollfd p = { shared, POLLIN | POLLOUT, 0 };
      (void) !read (p.fd, c, sizeof c);
      (void) !write (p.fd, "x", 1);
      poll (&p, 1, 1);
      p.events = POLLIN;
      poll (&p, 1, 1);
      tcgetattr (p.fd, &t);
    }
  return NULL;
}

/* Keep closing and opening a descriptor while some threads use it. */
static void
reopen_while_used (int (*reopen) (void))
{
  enum { THREADS = 3 };
  pthread_t threads[THREADS];
  double end = now () + 2000;

  shared = reopen ();
  CHECK (shared >= 0);
  for (int i = 0; i < THREADS; i++)
    {
      threads[i] = start_thread (use_shared, NULL);
    }
  while (now () < end)
    {
      spin_ms (rand () % 100 / 1e3);
      CHECK (close (shared) == 0);
      shared = reopen ();
      CHECK (shared >= 0);
    }
  finished = true;
  for (int i = 0; i < THREADS; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

RARE (reopen_used_slave, 15, "a slave can be closed while threads use it")
{
  open_raw_pty ();
  get_slave_name ();
  CHECK (close (slave) == 0);
  reopen_while_used (open_slave);
}

RARE (reopen_used_master, 15, "a master can be closed while threads use it")
{
  reopen_while_used (open_new_master);
}

/* Open, use and close a slave, again and again. */
static void *
use_own_slave (void *unused UNUSED)
{
  for (double end = now () + 2000; now () < end; )
    {
      struct termios t;
      char c;
      int fd = open_slave ();
      CHECK (fd >= 0);
      CHECK (tcgetattr (fd, &t) == 0);
      /* On Linux, it fails if another thread is writing just then. */
      CHECK (write (fd, "x", 1) == 1 || errno == EAGAIN);
      CHECK (read (fd, &c, 1) == -1 && errno == EAGAIN);
      CHECK (close (fd) == 0);
      spin_ms (rand () % 100 / 1e3);
    }
  return NULL;
}

static void *
discard_output (void *unused UNUSED)
{
  char buffer[4096];
  for (;;)
    {
      if (read (master, buffer, sizeof buffer) <= 0)
	{
	  sleep_ms (1);
	}
    }
  return NULL;
}

RARE (open_slave_in_threads, 15,
      "threads can open and close a slave at the same time")
{
  enum { THREADS = 3 };
  pthread_t threads[THREADS];

  open_raw_pty ();
  get_slave_name ();
  CHECK (close (slave) == 0);
  start_thread (discard_output, NULL);
  for (int i = 0; i < THREADS; i++)
    {
      threads[i] = start_thread (use_own_slave, NULL);
    }
  for (int i = 0; i < THREADS; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

/* ---- poll() ---- */

TEST (poll_many_slaves, 10, "poll() can wait for many slaves")
{
  enum { COUNT = 100 };	/* Windows can wait for 64 objects at once. */
  struct pollfd p[COUNT];

  open_raw_pty ();
  for (int i = 0; i < COUNT; i++)
    {
      p[i] = (struct pollfd) { fcntl (slave, F_DUPFD, 100), POLLIN, 0 };
      CHECK (p[i].fd >= 0);
    }
  CHECK (poll (p, COUNT, 100) == 0);
  pthread_t thread = start_thread (press_key, NULL);
  CHECK (poll (p, COUNT, 5000) > 0);
  CHECK (ends (thread, 5000));
  CHECK (poll (p, COUNT, 0) == COUNT);
}

/* Close *fd after 100 ms, while poll() waits for something. */
static void *
close_soon (void *fd)
{
  sleep_ms (100);
  CHECK (close (*(int *) fd) == 0);
  return NULL;
}

/* Check that poll() reports that closing hung up fd, even if events is 0. */
static void
wait_for_hangup (int fd, int *closing)
{
  CHECK (poll_one (fd, 0, 50) == 0);
  pthread_t thread = start_thread (close_soon, closing);
  CHECK (poll_one (fd, 0, -1) & POLLHUP);
  CHECK (ends (thread, 5000));
}

FIX (master_hangup, 10, "poll() tells a master that the slaves were closed")
{
  open_pty ();
  wait_for_hangup (master, &slave);
}

FIX (slave_hangup, 10, "poll() tells a slave that the master was closed")
{
  open_pty ();
  wait_for_hangup (slave, &master);
}

TEST (new_master_is_open, 10, "a master without a slave isn't hung up at first")
{
  master = posix_openpt (O_RDWR | O_NOCTTY);
  CHECK (master >= 0);
  CHECK (poll_one (master, 0, 50) == 0);
}

#ifdef __CYGWIN__
/* On Linux, poll() goes on with the old file. */

FIX (poll_closed_slave, 10, "poll() notices that another thread closed a slave")
{
  open_pty ();
  pthread_t thread = start_thread (close_soon, &slave);
  CHECK (poll_one (slave, POLLIN, -1) == POLLNVAL);
  CHECK (ends (thread, 5000));
}

FIX (poll_closed_master, 10,
     "poll() notices that another thread closed a master")
{
  open_pty ();
  pthread_t thread = start_thread (close_soon, &master);
  CHECK (poll_one (master, POLLIN, -1) == POLLNVAL);
  CHECK (ends (thread, 5000));
}

static void *
read_closed_slave (void *unused UNUSED)
{
  char c;
  CHECK (read (slave, &c, 1) == -1 && errno == EBADF);
  return NULL;
}

RARE (key_after_reopening, 10,
      "a closed slave doesn't take keys from a new one")
{
  open_raw_pty ();
  get_slave_name ();
  int old = slave;
  pthread_t thread = start_thread (read_closed_slave, NULL);
  sleep_ms (200);
  CHECK (close (slave) == 0);
  CHECK (open ("/dev/null", O_RDWR) == old);
  CHECK ((slave = open_slave ()) >= 0);
  type ("k");
  check_read (slave, "k");
  CHECK (ends (thread, 5000));
}

/* Make the descriptor a duplicate of /dev/null, which is always readable. */
static void *
replace_soon (void *fd)
{
  int null = open ("/dev/null", O_RDWR);
  CHECK (null >= 0);
  sleep_ms (100);
  CHECK (dup2 (null, *(int *) fd) == *(int *) fd);
  return NULL;
}

FIX (poll_replaced_slave, 10, "poll() goes on with what has replaced a slave")
{
  open_pty ();
  pthread_t thread = start_thread (replace_soon, &slave);
  CHECK (poll_one (slave, POLLIN, -1) == POLLIN);
  CHECK (ends (thread, 5000));
}

/* ---- Handles ---- */

/* Return how many handles stay open after each call of run(). */
static double
leaked_handles (void (*run) (void))
{
  enum { COUNT = 10 };
  int before = 0;
  for (int i = -COUNT; i < COUNT; i++)
    {
      if (i == 0)	/* Earlier calls may open something that stays open. */
	{
	  before = count_handles ();
	}
      run ();
    }
  return (double) (count_handles () - before) / COUNT;
}

static void
open_and_close_master (void)
{
  int fd = posix_openpt (O_RDWR | O_NOCTTY);
  CHECK (fd >= 0);
  CHECK (close (fd) == 0);
}

FIX (master_handles, 10, "opening and closing a master leaves no handle open")
{
  CHECK (leaked_handles (open_and_close_master) < 0.5);
}

static void
use_and_close_pty (void)
{
  open_raw_pty ();
  int copy = dup (slave);
  CHECK (!readable (slave, 1));
  use_terminal (NULL);
  CHECK (close (slave) == 0);
  CHECK (close (master) == 0);
  CHECK (close (copy) == 0);
}

FIX (pty_handles, 10, "using and closing a pty leaves no handle open")
{
  CHECK (leaked_handles (use_and_close_pty) < 0.5);
}

static void
change_mode (void)
{
  CHECK (chmod (slave_name, 0600) == 0);
  CHECK (chown (slave_name, -1, -1) == 0);
}

FIX (chmod_handles, 10, "chmod() and chown() of a slave leave no handle open")
{
  open_pty ();
  get_slave_name ();
  CHECK (leaked_handles (change_mode) < 0.5);
}

static void
call_system (void)
{
  CHECK (system (":") == 0);
}

static void
call_popen (void)
{
  FILE *f = popen (":", "r");
  CHECK (f);
  CHECK (pclose (f) == 0);
}

FIX (system_handles, 15, "system() and popen() leave no handle open")
{
  CHECK (leaked_handles (call_system) < 0.5);
  CHECK (leaked_handles (call_popen) < 0.5);
}

static int skipped_ptys;

/* Let posix_openpt() fail late to create a pty, because one of its pipes still
   exists, as if the process that had it was just ending. */
static void
skip_pty (void)
{
  wchar_t key[100];
  char path[500];
  int fd = posix_openpt (O_RDWR | O_NOCTTY);
  CHECK (fd >= 0);
  int number = pty_number (fd);
  CHECK (close (fd) == 0);
  CHECK (cygwin_internal (CW_GET_INSTKEY, key) == 0);
  snprintf (path, sizeof path, "\\\\.\\pipe\\cygwin-%ls-pty%d-master-ctl", key,
	    number);
  HANDLE pipe = CreateNamedPipeA (path, PIPE_ACCESS_DUPLEX, 0, 1, 100, 100, 0,
				  NULL);
  if (pipe == INVALID_HANDLE_VALUE)
    {
      return;	/* Another process has got the pty with that number. */
    }
  CHECK ((fd = posix_openpt (O_RDWR | O_NOCTTY)) >= 0);
  CHECK (pty_number (fd) != number);
  CHECK (close (fd) == 0);
  CHECK (CloseHandle (pipe));
  skipped_ptys++;
}

FIX (skip_pty_handles, 10,
     "posix_openpt() skips a pty that isn't closed yet, and leaks no handle")
{
  CHECK (leaked_handles (skip_pty) < 0.5);
  CHECK (skipped_ptys > 0);
}

static int
count_all_handles (HANDLE handle)
{
  PUBLIC_OBJECT_BASIC_INFORMATION info;
  CHECK (NtQueryObject (handle, ObjectBasicInformation, &info, sizeof info,
			NULL) == 0);
  return info.HandleCount;
}

TEST (handles_after_exec, 10,
     "a program that closes the terminal doesn't keep its mutexes open")
{
  int status;
  open_pty ();
  CHECK (fcntl (master, F_SETFD, FD_CLOEXEC) == 0);
  CHECK (fcntl (slave, F_SETFD, FD_CLOEXEC) == 0);
  HANDLE mutex = open_shared (NtOpenMutant, "cygtty.output.mutex",
			      pty_number (master));
  CHECK (mutex);
  int before = count_all_handles (mutex);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (dup2 (slave, 9) == 9);
      execl ("/bin/sh", "sh", "-c", "exec 9>&-; kill -STOP $$", NULL);
      _exit (FAILED);
    }
  CHECK (waitpid (pid, &status, WUNTRACED) == pid && WIFSTOPPED (status));
  /* The process from before exec() might still be about to end. */
  while (count_all_handles (mutex) != before)
    {
      sleep_ms (1);
    }
}
#endif

/* ---- Line editing, signals, etc. ---- */

TEST (line_editing, 10, "a slave reads the edited line")
{
  char line[100];
  open_pty ();
  type ("wrong\025one two\027tja\177\177hree\n");
  CHECK (read (slave, line, sizeof line) == 10);
  CHECK (memcmp (line, "one three\n", 10) == 0);
}

TEST (typed_before_raw, 10, "what was typed before raw mode comes first")
{
  open_pty ();
  type ("abc");
  make_raw ();
  type ("d");
  check_read (slave, "abcd");
}

TEST (end_of_file, 10, "Ctrl+D ends a line or a file")
{
  char line[100];
  open_pty ();
  type ("abc\004");
  CHECK (read (slave, line, sizeof line) == 3);
  type ("\004");
  CHECK (read (slave, line, sizeof line) == 0);
  type ("d\n");
  CHECK (read (slave, line, sizeof line) == 2);
}

TEST (echo, 10, "a terminal gets what is typed")
{
  open_pty ();
  type ("abc\n");
  check_read (master, "abc\r\n");
  check_read (slave, "abc\n");
  CHECK (write (slave, "def\n", 4) == 4);
  check_read (master, "def\r\n");
  CHECK (!readable (master, 100));
}

/* Make the slave the controlling terminal of this session leader. */
static void
control_session (void)
{
  CHECK (ioctl (slave, TIOCSCTTY, 0) == 0);
  CHECK (tcgetpgrp (slave) == getpgrp ());
}

static volatile sig_atomic_t last_signal;

static void
note_signal (int signal)
{
  last_signal = signal;
}

TEST (keys_send_signals, 10, "Ctrl+C, Ctrl+\\ and Ctrl+Z send signals")
{
  static const int wanted[] = { SIGINT, SIGQUIT, SIGTSTP };
  char line[100];

  open_pty ();
  control_session ();
  for (int i = 0; i < 3; i++)
    {
      static const char *const keys[] = { "a\003", "b\034", "c\032" };
      signal (wanted[i], note_signal);
      type (keys[i]);
      while (last_signal != wanted[i])
	{
	  sleep_ms (1);
	}
    }
  /* Each signal has discarded what was typed before. */
  type ("d\n");
  CHECK (read (slave, line, sizeof line) == 2);
  CHECK (line[0] == 'd');
}

TEST (closed_master, 10, "closing the master sends SIGHUP and ends read()")
{
  char c;
  open_pty ();
  control_session ();
  signal (SIGHUP, note_signal);
  pthread_t thread = start_thread (close_soon, &master);
  CHECK (read (slave, &c, 1) <= 0);
  while (last_signal != SIGHUP)
    {
      sleep_ms (1);
    }
  CHECK (write (slave, "x", 1) == -1 && errno == EIO);
  CHECK (ends (thread, 5000));
}

TEST (closed_slave, 10, "a master reads what is left after the last close()")
{
  char c;
  open_pty ();
  CHECK (write (slave, "bye", 3) == 3);
  CHECK (close (slave) == 0);
  check_read (master, "bye");
  CHECK (read (master, &c, 1) == -1 && errno == EIO);
}

TEST (reopened_slave, 10, "a slave can be opened again after the last close()")
{
  open_raw_pty ();
  get_slave_name ();
  for (int i = 0; i < 3; i++)
    {
      CHECK (!readable (slave, 10));
      CHECK (close (slave) == 0);
      CHECK ((slave = open_slave ()) >= 0);
      use_terminal (NULL);
    }
}

FIX (new_pty_not_stopped, 10,
     "a new pty gets input after tcflow() has stopped that of the last one")
{
  char line[10];
  open_pty ();
  CHECK (tcflow (slave, TCIOFF) == 0);
  CHECK (close (slave) == 0 && close (master) == 0);
  /* The new one usually has the same number. */
  CHECK (openpty (&master, &slave, NULL, NULL, NULL) == 0);
  set_nonblocking (slave, true);
  type ("abc\n");
  CHECK (readable (slave, 1000));
  ssize_t length = read (slave, line, sizeof line);
  allow_input (slave);	/* for the next tests */
  CHECK (length == 4);
}

TEST (controlling_terminal, 10,
      "/dev/tty works after all descriptors are closed")
{
  open_pty ();
  control_session ();
  CHECK (close (slave) == 0);
  slave = open ("/dev/tty", O_RDWR);
  CHECK (slave >= 0);
  type ("abc\n");
  check_read (slave, "abc\n");
}

static void
leave_session (void *unused UNUSED)
{
  CHECK (open ("/dev/tty", O_RDWR) >= 0);
  CHECK (setsid () == getpid ());
  CHECK (open ("/dev/tty", O_RDWR) == -1 && errno == ENXIO);
}

TEST (setsid_leaves_terminal, 10, "a new session has no controlling terminal")
{
  open_pty ();
  control_session ();
  CHECK (succeeds (start_child (leave_session, NULL)));
  CHECK (open ("/dev/tty", O_RDWR) >= 0);
}

#ifdef __CYGWIN__
static void
use_dup_of_slave (void *unused UNUSED)
{
  CHECK ((master = posix_openpt (O_RDWR | O_NOCTTY)) >= 0);
  CHECK (grantpt (master) == 0 && unlockpt (master) == 0);
  CHECK ((slave = open (ptsname (master), O_RDWR | O_NOCTTY)) >= 0);
  make_raw ();
  use_terminal (NULL);
  CHECK (close (dup (slave)) == 0);
  use_terminal (NULL);
}

/* A program has never had a controlling terminal if its parent isn't a Cygwin
   process and it has no console.  So the next test starts this program once
   more, with CreateProcess(), which gets here before main().  Only its child
   processes had the problem, because they don't lead a session. */
static void __attribute__ ((constructor))
fork_without_terminal (void)
{
  if (getenv ("WITHOUT_TERMINAL"))
    {
      CHECK (succeeds (start_child (use_dup_of_slave, NULL)));
      _exit (0);
    }
}

FIX (dup_without_terminal, 20,
     "a slave works after dup() without a controlling terminal")
{
  char path[MAX_PATH];
  HANDLE error = (HANDLE) get_osfhandle (2);
  STARTUPINFO startup = { .cb = sizeof startup, .hStdError = error,
			  .dwFlags = STARTF_USESTDHANDLES };
  PROCESS_INFORMATION process;
  DWORD status;

  CHECK (GetModuleFileName (NULL, path, sizeof path));
  CHECK (SetEnvironmentVariable ("WITHOUT_TERMINAL", "1"));
  CHECK (CreateProcess (path, NULL, NULL, NULL, TRUE, DETACHED_PROCESS, NULL,
			NULL, &startup, &process));
  CHECK (WaitForSingleObject (process.hProcess, INFINITE) == WAIT_OBJECT_0);
  CHECK (GetExitCodeProcess (process.hProcess, &status) && status == 0);
}
#endif

static void
read_line_in_background (void *unused UNUSED)
{
  char line[100];
  CHECK (setpgid (0, 0) == 0);
  CHECK (read (slave, line, sizeof line) == 5);
}

TEST (background_read, 10, "SIGTTIN stops a background process that reads")
{
  int status;
  open_pty ();
  control_session ();
  signal (SIGTTOU, SIG_IGN);
  pid_t pid = start_child (read_line_in_background, NULL);
  CHECK (waitpid (pid, &status, WUNTRACED) == pid);
  CHECK (WIFSTOPPED (status) && WSTOPSIG (status) == SIGTTIN);
  CHECK (tcsetpgrp (slave, pid) == 0);
  CHECK (kill (pid, SIGCONT) == 0);
  type ("line\n");
  CHECK (succeeds (pid));
}

#ifdef __CYGWIN__
/* On Linux, only read() cares about that. */

static void
poll_in_background (void *writer)
{
  CHECK (setpgid (0, 0) == 0);
  CHECK (poll_one (slave, POLLIN, 100) == 0);
  CHECK (write (*(int *) writer, "x", 1) == 1);
  poll_one (slave, POLLIN, -1);
  CHECK (write (*(int *) writer, "y", 1) == 1);
}

static void
start_poll_and_end (void *fds)
{
  char c;
  start_child (poll_in_background, (int *) fds + 1);
  CHECK (read (*(int *) fds, &c, 1) == 1 && c == 'x');
  sleep_ms (100);
}

TEST (orphaned_poll, 10,
      "poll() notices that nobody can move it to the foreground anymore")
{
  int fds[2];
  char c;
  open_pty ();
  control_session ();
  CHECK (pipe (fds) == 0);
  CHECK (succeeds (start_child (start_poll_and_end, fds)));
  CHECK (read (fds[0], &c, 1) == 1 && c == 'y');
}
#endif

TEST (packet_mode, 10, "in packet mode, output comes after a zero byte")
{
  int on = 1;
  char buffer[5000];

  open_raw_pty ();
  CHECK (ioctl (master, TIOCPKT, &on) == 0);
  CHECK (write (slave, "abc", 3) == 3);
  CHECK (read (master, buffer, sizeof buffer) == 4);
  CHECK (memcmp (buffer, "\0abc", 4) == 0);
}

TEST (discard_input, 10, "tcflush() discards what was typed")
{
  open_raw_pty ();
  type ("wrong");
  CHECK (readable (slave, 5000));
  CHECK (tcflush (slave, TCIFLUSH) == 0);
  CHECK (!readable (slave, 100));
  CHECK (others_can_use_terminal ());
}
