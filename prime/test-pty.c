/* test-pty.c: check what the commits on the branch prime fix (see README.md).

   Run this in any Cygwin.  It takes about 17 seconds, prints a line for each
   check, and exits with status 0 if all of them passed.  With an official DLL,
   all of them fail. */

#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <pty.h>
#include <setjmp.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/cygwin.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/timerfd.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <windows.h>

static bool all_passed = true;

/* Print the result of a check.
   what: what should be true
   value, unit: what was measured */
static void
report (bool passed, const char *what, double value, const char *unit)
{
  printf ("%s  %s: %.1f %s\n", passed ? "ok    " : "FAILED", what, value, unit);
  fflush (stdout);
  all_passed = all_passed && passed;
}

/* Return the time in milliseconds.  All processes have the same clock. */
static double
now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

/* Turn off echo, line editing, etc. on the pty slave fd. */
static void
make_raw (int fd)
{
  struct termios t;
  tcgetattr (fd, &t);
  cfmakeraw (&t);
  tcsetattr (fd, TCSANOW, &t);
}

/* Wait until there is something to read from fd, for up to ms milliseconds.
   Return whether there is. */
static bool
readable (int fd, int ms)
{
  struct pollfd p = { fd, POLLIN };
  return poll (&p, 1, ms) > 0;
}

/* Run program on a new pty, in a process of its own, and set *master to the
   pty's master.  Return the PID. */
static pid_t
start (void (*program) (void), int *master)
{
  pid_t pid = forkpty (master, NULL, NULL, NULL);
  if (pid < 0)
    {
      perror ("forkpty");
      exit (2);
    }
  if (pid == 0)
    {
      program ();
      _exit (0);
    }
  return pid;
}

/* End the program pid, which start() returned, and close its pty. */
static void
finish (pid_t pid, int master)
{
  kill (pid, SIGKILL);
  close (master);
  waitpid (pid, NULL, 0);
}

/* Reply to each byte with the time of the reply, 3 ms later. */
static void
reply_later (void)
{
  char c;
  make_raw (0);
  while (read (0, &c, 1) == 1)
    {
      double end = now () + 3;
      while (now () < end)
	{
	}
      end = now ();
      write (1, &end, sizeof end);
    }
}

static void
check_reply (void)
{
  enum { COUNT = 50 };
  double late = 0;
  int master, replies = 0;
  pid_t pid = start (reply_later, &master);

  usleep (300000);
  while (replies < COUNT)
    {
      double noticed, sent;
      usleep (rand () % 16000);
      write (master, "k", 1);
      if (!readable (master, 5000))
	{
	  break;
	}
      noticed = now ();
      if (read (master, &sent, sizeof sent) != sizeof sent)
	{
	  break;
	}
      late += noticed - sent;
      replies++;
    }
  finish (pid, master);
  report (replies == COUNT && late / COUNT < 3,
	  "poll() on a master notices output soon", late / COUNT, "ms late");
}

/* What check_key() and press_key() share */
static struct
{
  int master;
  double time;
} key;

static void *
press_key (void *unused)
{
  usleep (50000 + rand () % 16000);
  key.time = now ();
  write (key.master, "k", 1);
  return NULL;
}

static void
check_key (void)
{
  enum { COUNT = 30 };
  double late = 0;
  int slave;

  openpty (&key.master, &slave, NULL, NULL, NULL);
  make_raw (slave);
  for (int i = 0; i < COUNT; i++)
    {
      pthread_t thread;
      char c;
      pthread_create (&thread, NULL, press_key, NULL);
      readable (slave, 5000);
      late += now ();
      pthread_join (thread, NULL);
      late -= key.time;
      read (slave, &c, 1);
    }
  close (slave);
  close (key.master);
  report (late / COUNT < 3, "poll() on a slave notices keys soon",
	  late / COUNT, "ms late");
}

enum { FLOOD_SIZE = 10000000 };

/* Write FLOOD_SIZE bytes. */
static void
write_much (void)
{
  static char data[50000];
  make_raw (0);
  for (int written = 0; written < FLOOD_SIZE; )
    {
      ssize_t n = write (1, data, sizeof data);
      if (n <= 0)
	{
	  _exit (1);
	}
      written += n;
    }
  pause ();
}

static void
check_speed (void)
{
  static char buffer[65536];
  int master, received = 0;
  double begin = 0;
  pid_t pid = start (write_much, &master);

  while (received < FLOOD_SIZE && readable (master, 5000))
    {
      if (received == 0)
	{
	  begin = now ();
	}
      ssize_t n = read (master, buffer, sizeof buffer);
      if (n <= 0)
	{
	  break;
	}
      received += n;
    }
  double speed = received / (now () - begin) / 1e3;
  finish (pid, master);
  report (received == FLOOD_SIZE && speed > 15, "much output is fast",
	  speed, "MB/s");
}

/* Run a Windows program which reads a line, and wait until it ends. */
static void
run_native (void)
{
  if (fork () == 0)
    {
      execl (getenv ("COMSPEC"), "cmd.exe", "/v:on", "/c",
	     "set /p x=ready: & echo got !x!", NULL);
      _exit (1);
    }
  wait (NULL);
}

/* Wait for input on one descriptor of the terminal and for output on another,
   then start a Windows program. */
static void
select_and_run_native (void)
{
  fd_set in, out;
  struct timeval timeout = { 0, 50000 };

  FD_ZERO (&in);
  FD_ZERO (&out);
  FD_SET (0, &in);
  FD_SET (1, &out);
  select (2, &in, &out, NULL, &timeout);
  run_native ();
}

static void *
read_key (void *unused)
{
  char c;
  read (0, &c, 1);
  return NULL;
}

/* Cancel a thread which waits for a key, then start a Windows program. */
static void
cancel_and_run_native (void)
{
  pthread_t thread;
  pthread_create (&thread, NULL, read_key, NULL);
  usleep (200000);
  pthread_cancel (thread);
  pthread_join (thread, NULL);
  run_native ();
}

static sigjmp_buf prompt;

static void
jump_to_prompt (int signal)
{
  siglongjmp (prompt, 1);
}

/* Do what dash does after Ctrl+C:  Let the handler of a signal jump out of
   read().  Then start a Windows program. */
static void
jump_and_run_native (void)
{
  signal (SIGALRM, jump_to_prompt);
  if (sigsetjmp (prompt, 1) == 0)
    {
      ualarm (200000, 0);
      read_key (NULL);
    }
  run_native ();
}

/* Check that the Windows program which program() runs gets keyboard input.
   what: what should be true */
static void
check_native (void (*program) (void), const char *what)
{
  char output[10000] = "";
  size_t length = 0;
  int master;
  bool typed = false;
  double begin = now ();
  pid_t pid = start (program, &master);

  while (!strstr (output, "got hello") && length < sizeof output - 1
	 && readable (master, typed ? 3000 : 10000)) /* it starts slowly */
    {
      ssize_t n = read (master, output + length, sizeof output - 1 - length);
      if (n <= 0)
	{
	  break;
	}
      length += n;
      output[length] = '\0';
      if (!typed && strstr (output, "ready"))
	{
	  typed = true;
	  usleep (200000);
	  write (master, "hello\r", 6);
	}
    }
  double took = now () - begin;
  bool passed = strstr (output, "got hello");
  finish (pid, master);
  report (passed, what, took, "ms");
}

/* Be a terminal which stops reading during a flood of output, then exits.
   Write the PID of the program that runs in the terminal to pid_pipe. */
static void
be_closing_terminal (int pid_pipe)
{
  int master;
  pid_t writer = start (write_much, &master);
  write (pid_pipe, &writer, sizeof writer);
  readable (master, 5000);
  usleep (300000);
  close (master);
  _exit (0);
}

static void
check_close (void)
{
  const int limit = 4000;
  double begin = now ();
  int pid_pipe[2];
  pid_t terminal, writer;

  pipe (pid_pipe);
  terminal = fork ();
  if (terminal == 0)
    {
      be_closing_terminal (pid_pipe[1]);
    }
  close (pid_pipe[1]);
  if (read (pid_pipe[0], &writer, sizeof writer) != sizeof writer)
    {
      report (false, "a terminal starts", now () - begin, "ms");
      return;
    }
  while (waitpid (terminal, NULL, WNOHANG) == 0 && now () - begin < limit)
    {
      usleep (10000);
    }
  double took = now () - begin;
  if (took >= limit)
    {
      /* Without the writer, close() ends. */
      kill (writer, SIGKILL);
      waitpid (terminal, NULL, 0);
    }
  report (took < limit, "a terminal can close during a flood of output", took,
	  "ms");
}

/* An idle shell waits in select() for keys. */
static void
check_idle (void)
{
  enum { COUNT = 3, MS = 1000 };
  int master, slave;
  double used = 1e9;

  openpty (&master, &slave, NULL, NULL, NULL);
  /* Once in a while, something else in the process needs much more, so use the
     lowest value. */
  for (int i = 0; i < COUNT; i++)
    {
      ULONG64 before, after;
      QueryProcessCycleTime (GetCurrentProcess (), &before);
      readable (slave, MS);
      QueryProcessCycleTime (GetCurrentProcess (), &after);
      double cycles = (after - before) / 1e3 / MS;
      used = cycles < used ? cycles : used;
    }
  close (slave);
  close (master);
  report (used < 2, "waiting for keys uses little CPU time", used,
	  "million cycles per second");
}

/* Close the descriptor fds[1], and make it a duplicate of fds[0], which is
   always readable. */
static void *
replace (void *fds)
{
  usleep (50000);
  dup2 (((int *) fds)[0], ((int *) fds)[1]);
  return NULL;
}

static void
check_replace (void)
{
  int master, fds[2];
  pthread_t thread;

  fds[0] = open ("/dev/null", O_RDWR);
  openpty (&master, &fds[1], NULL, NULL, NULL);
  pthread_create (&thread, NULL, replace, fds);
  double begin = now ();
  struct pollfd p = { fds[1], POLLIN };
  bool noticed = poll (&p, 1, 3000) > 0 && p.revents == POLLIN;
  double took = now () - begin;
  pthread_join (thread, NULL);
  close (master);
  close (fds[0]);
  close (fds[1]);
  report (noticed, "poll() notices if another thread replaces a slave", took,
	  "ms");
}

/* Wait for a descriptor that can't be open, and for one that never is ready. */
static void
check_not_open (void)
{
  int idle[2], status = -1;
  double begin = now ();

  pipe (idle);
  pid_t pid = fork ();
  if (pid == 0)
    {
      struct pollfd p[2] = { { INT_MAX, POLLIN }, { idle[0], POLLIN } };
      alarm (3);
      _exit (poll (p, 2, -1) == 1 && p[0].revents == POLLNVAL ? 0 : 1);
    }
  waitpid (pid, &status, 0);
  double took = now () - begin;
  close (idle[0]);
  close (idle[1]);
  report (status == 0, "poll() returns if a descriptor isn't open", took, "ms");
}

static void *
close_later (void *fd)
{
  usleep (50000);
  close (*(int *) fd);
  return NULL;
}

/* Wait for closing[0], which another thread closes, and for an idle pipe. */
static void
check_close_one (int closing[2], const char *what)
{
  int idle[2];
  pthread_t thread;

  pipe (idle);
  struct pollfd p[2] = { { closing[0], POLLIN }, { idle[0], POLLIN } };
  pthread_create (&thread, NULL, close_later, &closing[0]);
  double begin = now ();
  bool noticed = poll (p, 2, 3000) == 1 && p[0].revents == POLLNVAL;
  double took = now () - begin;
  pthread_join (thread, NULL);
  close (closing[1]);
  close (idle[0]);
  close (idle[1]);
  /* If it returns at once, there was nothing to close. */
  report (noticed && took > 25 && took < 2000, what, took, "ms");
}

/* What check_recv() and close_and_open() share */
static struct
{
  int sockets[2];
  volatile bool ended;
} receiver;

/* Close the socket that recv() waits for, and open other things, which get the
   values of its handles.  Keep them until recv() has ended, or for 600 ms. */
static void *
close_and_open (void *unused)
{
  int pipes[10][2];

  usleep (75000);	/* recv() looks around every 50 ms, so close it in between. */
  close (receiver.sockets[0]);
  for (int i = 0; i < 10; i++)
    {
      pipe (pipes[i]);
    }
  for (int i = 0; i < 60 && !receiver.ended; i++)
    {
      usleep (10000);
    }
  for (int i = 0; i < 10; i++)
    {
      close (pipes[i][0]);
      close (pipes[i][1]);
    }
  return NULL;
}

static void
check_recv (void)
{
  double longest = 0;
  bool failed = true;

  /* Without the fix, it ends in time once in a while. */
  for (int i = 0; i < 3; i++)
    {
      pthread_t thread;
      char c;
      socketpair (AF_UNIX, SOCK_STREAM, 0, receiver.sockets);
      receiver.ended = false;
      pthread_create (&thread, NULL, close_and_open, NULL);
      double begin = now ();
      ssize_t res = recv (receiver.sockets[0], &c, 1, 0);
      double took = now () - begin;
      receiver.ended = true;
      /* If it returns at once, there was nothing to close. */
      failed = failed && res == -1 && took > 50;
      longest = took > longest ? took : longest;
      pthread_join (thread, NULL);
      close (receiver.sockets[1]);
    }
  report (failed && longest < 500,
	  "recv() ends if another thread closes the socket", longest, "ms");
}

static char fifo[PATH_MAX], slave[PATH_MAX];

static int
open_fifo (void)
{
  return open (fifo, O_RDWR | O_NONBLOCK);
}

static int
open_timerfd (void)
{
  struct itimerspec ms = { { 0, 1000000 }, { 0, 1000000 } };
  int fd = timerfd_create (CLOCK_MONOTONIC, TFD_NONBLOCK);
  timerfd_settime (fd, 0, &ms, NULL);
  return fd;
}

static int
open_slave (void)
{
  return open (slave, O_RDWR | O_NOCTTY | O_NONBLOCK);
}

static volatile bool stop_using;

static void *
use (void *fd)
{
  while (!stop_using)
    {
      char c[64];
      struct pollfd p = { *(int *) fd, POLLIN };
      read (p.fd, c, sizeof c);
      poll (&p, 1, 1);
    }
  return NULL;
}

/* Keep closing and reopening a descriptor while other threads use it. */
static void
close_while_used (int (*reopen) (void))
{
  enum { THREADS = 3, MS = 2000 };
  pthread_t threads[THREADS];
  double end = now () + MS;
  int fd = reopen ();
  if (fd < 0)
    _exit (1);

  for (int i = 0; i < THREADS; i++)
    {
      pthread_create (&threads[i], NULL, use, &fd);
    }
  while (now () < end)
    {
      double pause = now () + rand () % 100 / 1e3;
      while (now () < pause)
	{
	}
      close (fd);
      fd = reopen ();
    }
  stop_using = true;
  for (int i = 0; i < THREADS; i++)
    {
      pthread_join (threads[i], NULL);
    }
}

static void
check_close_while_used (void)
{
  enum { COUNT = 3, DEADLINE = 6000 };
  int (*reopen[COUNT]) (void) = { open_fifo, open_timerfd, open_slave };
  pid_t pids[COUNT];
  int master, unused, survived = 0;

  snprintf (fifo, sizeof fifo, "/tmp/test-pty-%d", (int) getpid ());
  mkfifo (fifo, 0600);
  openpty (&master, &unused, slave, NULL, NULL);
  close (unused);
  double end = now () + DEADLINE;
  for (int i = 0; i < COUNT; i++)
    {
      pids[i] = fork ();
      if (pids[i] < 0)
	{
	  perror ("fork");
	  exit (2);
	}
      if (pids[i] == 0)
	{
	  close_while_used (reopen[i]);
	  _exit (0);
	}
    }
  for (int i = 0; i < COUNT; i++)
    {
      int status = -1;
      while (waitpid (pids[i], &status, WNOHANG) == 0)
	{
	  if (now () > end)
	    {
	      /* A process that hangs in close() ignores SIGKILL. */
	      DWORD id = cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pids[i]);
	      HANDLE process = OpenProcess (PROCESS_TERMINATE, FALSE, id);
	      TerminateProcess (process, 1);
	      CloseHandle (process);
	      waitpid (pids[i], &status, 0);
	      status = -1;
	      break;
	    }
	  usleep (10000);
	}
      survived += status == 0;
    }
  unlink (fifo);
  close (master);
  report (survived == COUNT,
	  "a FIFO, a timerfd and a slave can be closed while threads use them",
	  survived, "of 3");
}

int
main (void)
{
  struct utsname u;
  int fds[2];
  uname (&u);
  printf ("Testing Cygwin %s\n", u.release);
  check_key ();
  check_idle ();
  check_reply ();
  check_speed ();
  check_native (select_and_run_native,
		"a Windows program gets keyboard input after select()");
  check_native (cancel_and_run_native,
		"a Windows program gets keyboard input after a cancelled read()");
  check_native (jump_and_run_native,
		"a Windows program gets keyboard input after siglongjmp()");
  check_close ();
  check_replace ();
  check_not_open ();
  pipe (fds);
  check_close_one (fds, "poll() tells which pipe another thread closed");
  socketpair (AF_UNIX, SOCK_STREAM, 0, fds);
  check_close_one (fds, "poll() tells which socket another thread closed");
  check_recv ();
  check_close_while_used ();
  return all_passed ? 0 : 1;
}
