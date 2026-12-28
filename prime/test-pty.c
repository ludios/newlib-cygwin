/* test-pty.c: check what the commits on the branch prime fix (see README.md).

   Run this in any Cygwin.  It takes about 13 seconds, prints a line for each
   check, and exits with status 0 if all of them passed.  With an official DLL,
   all of them fail. */

#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <pty.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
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

/* Wait for input on one descriptor of the terminal and for output on another,
   then start a Windows program which reads a line, and wait until it ends. */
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
  if (fork () == 0)
    {
      execl (getenv ("COMSPEC"), "cmd.exe", "/v:on", "/c",
	     "set /p x=ready: & echo got !x!", NULL);
      _exit (1);
    }
  wait (NULL);
}

static void
check_native (void)
{
  char output[10000] = "";
  size_t length = 0;
  int master;
  bool typed = false;
  double begin = now ();
  pid_t pid = start (select_and_run_native, &master);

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
  report (passed, "a Windows program gets keyboard input after select()",
	  took, "ms");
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
  enum { SECONDS = 2 };
  int master, slave;
  ULONG64 before, after;

  openpty (&master, &slave, NULL, NULL, NULL);
  QueryProcessCycleTime (GetCurrentProcess (), &before);
  readable (slave, SECONDS * 1000);
  QueryProcessCycleTime (GetCurrentProcess (), &after);
  close (slave);
  close (master);
  double used = (after - before) / 1e6 / SECONDS;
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

int
main (void)
{
  struct utsname u;
  uname (&u);
  printf ("Testing Cygwin %s\n", u.release);
  check_key ();
  check_idle ();
  check_reply ();
  check_speed ();
  check_native ();
  check_close ();
  check_replace ();
  return all_passed ? 0 : 1;
}
