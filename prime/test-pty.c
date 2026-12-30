/* test-pty.c: check what the commits on the branch prime fix (see README.md).

   Run this in any Cygwin.  It takes about 26 seconds, prints a line for each
   check, and exits with status 0 if all of them passed.  With an official DLL,
   all of them fail. */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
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
#include <sys/file.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/timerfd.h>
#include <sys/un.h>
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

/* Wait until the process pid ends, but only until the time end, then end it.
   Return its exit status, or -1 if it didn't end by itself. */
static int
wait_until (pid_t pid, double end)
{
  int status;
  while (waitpid (pid, &status, WNOHANG) == 0)
    {
      if (now () > end)
	{
	  /* A process that hangs in close() ignores SIGKILL. */
	  DWORD id = cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid);
	  HANDLE process = OpenProcess (PROCESS_TERMINATE, FALSE, id);
	  TerminateProcess (process, 1);
	  CloseHandle (process);
	  waitpid (pid, &status, 0);
	  return -1;
	}
      usleep (10000);
    }
  return WIFEXITED (status) ? WEXITSTATUS (status) : -1;
}

/* Run check(), which returns whether it passed, in a process of its own, for up
   to ms milliseconds, and report the result and how long it took. */
static void
run_check (bool (*check) (void), int ms, const char *what)
{
  double begin = now ();
  pid_t pid = fork ();
  if (pid == 0)
    {
      _exit (check () ? 0 : 1);
    }
  bool passed = wait_until (pid, begin + ms) == 0;
  report (passed, what, now () - begin, "ms");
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
   early: type while Windows waits for the terminal to tell where the cursor is
   what: what should be true */
static void
check_native (void (*program) (void), bool early, const char *what)
{
  char output[10000] = "", *seen = output;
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
      char *question = strstr (seen, "\033[6n");
      if (early && question)
	{
	  const char *answer = typed ? "\033[1;1R" : "\033[1;1Rhello\r";
	  seen = question + 4;
	  typed = true;
	  write (master, answer, strlen (answer));
	}
      if (!typed && !early && strstr (output, "ready"))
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

/* Be a terminal, or two processes of one, which stops reading during a flood of
   output, then exits.  Write the PID of the program that runs in the terminal
   to pid_pipe. */
static void
be_closing_terminal (int processes, int pid_pipe)
{
  int master;
  pid_t writer = start (write_much, &master), other = 0;
  write (pid_pipe, &writer, sizeof writer);
  readable (master, 5000);
  if (processes == 2)
    {
      other = fork ();
    }
  usleep (300000);
  close (master);
  if (other > 0)
    {
      waitpid (other, NULL, 0);
    }
  _exit (0);
}

static void
check_close (int processes, const char *what)
{
  const int limit = 4000;
  double begin = now ();
  int pid_pipe[2];
  pid_t terminal, writer;

  pipe (pid_pipe);
  terminal = fork ();
  if (terminal == 0)
    {
      be_closing_terminal (processes, pid_pipe[1]);
    }
  close (pid_pipe[1]);
  if (read (pid_pipe[0], &writer, sizeof writer) != sizeof writer)
    {
      report (false, "a terminal starts", now () - begin, "ms");
      return;
    }
  close (pid_pipe[0]);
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
  report (took < limit, what, took, "ms");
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
static bool
notices_not_open (void)
{
  int idle[2];
  pipe (idle);
  struct pollfd p[2] = { { INT_MAX, POLLIN }, { idle[0], POLLIN } };
  return poll (p, 2, -1) == 1 && p[0].revents == POLLNVAL;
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
      survived += wait_until (pids[i], end) == 0;
    }
  unlink (fifo);
  close (master);
  report (survived == COUNT,
	  "a FIFO, a timerfd and a slave can be closed while threads use them",
	  survived, "of 3");
}

/* Return whether a nonblocking write() to fd fails if there is no space, and
   poll() knows that. */
static bool
can_be_full (int fd)
{
  static char data[30000];
  struct pollfd p = { fd, POLLOUT };
  fcntl (fd, F_SETFL, O_NONBLOCK);
  while (write (fd, data, sizeof data) > 0)
    {
    }
  return errno == EAGAIN && poll (&p, 1, 0) == 0;
}

static bool
notices_full (void)
{
  int master, slave;
  snprintf (fifo, sizeof fifo, "/tmp/test-pty-%d", (int) getpid ());
  mkfifo (fifo, 0600);
  int fd = open (fifo, O_RDWR);
  unlink (fifo);
  openpty (&master, &slave, NULL, NULL, NULL);
  make_raw (slave);
  return can_be_full (fd) && can_be_full (slave) && can_be_full (master);
}

/* Wait only for the end of the other side, and for less than a millisecond. */
static bool
polls_like_linux (void)
{
  int fds[2];
  struct timespec wait = { 0, 300000 };

  pipe (fds);
  double begin = now ();
  ppoll (NULL, 0, &wait, NULL);
  bool waited = now () - begin >= 0.3;
  close (fds[1]);
  struct pollfd p = { fds[0], 0 };
  return poll (&p, 1, 1000) == 1 && p.revents == POLLHUP && waited;
}

static bool
keeps_no_handles (void)
{
  enum { COUNT = 20 };
  DWORD before, after;

  for (int i = 0; i < 2 * COUNT; i++)
    {
      int master, slave;
      /* The first ones might open something that stays open. */
      if (i == COUNT)
	{
	  GetProcessHandleCount (GetCurrentProcess (), &before);
	}
      openpty (&master, &slave, NULL, NULL, NULL);
      close (slave);
      close (master);
      system (":");
    }
  GetProcessHandleCount (GetCurrentProcess (), &after);
  return after < before + COUNT / 2;
}

/* Let a process read() to an invalid address, then write to its terminal. */
static bool
survives_invalid_pointer (void)
{
  int master, slave, failed[2];
  char c;

  openpty (&master, &slave, NULL, NULL, NULL);
  make_raw (slave);
  pipe (failed);
  write (master, "k", 1);
  pid_t pid = fork ();
  if (pid == 0)
    {
      alarm (5);
      bool efault = read (slave, (void *) 1, 1) == -1 && errno == EFAULT;
      write (failed[1], efault ? "y" : "n", 1);
      pause ();
    }
  read (failed[0], &c, 1);
  bool written = write (master, "k", 1) == 1;
  kill (pid, SIGKILL);
  return c == 'y' && written;
}

/* Close and replace duplicates of a descriptor that has a lock, while the
   process has another kind of lock on the file, too. */
static bool
keeps_lock (void)
{
  struct flock whole_file = { F_RDLCK, SEEK_SET };
  char name[32];
  snprintf (name, sizeof name, "/tmp/test-pty-%d", (int) getpid ());
  int fd = open (name, O_RDWR | O_CREAT, 0600);
  int copy = dup (fd), copy2 = dup (fd), other = open (name, O_RDWR);
  unlink (name);
  return flock (fd, LOCK_SH) == 0
	 && fcntl (other, F_SETLK, &whole_file) == 0
	 && close (copy) == 0
	 && dup2 (other, copy2) == copy2
	 && flock (other, LOCK_EX | LOCK_NB) < 0 && errno == EWOULDBLOCK;
}

static volatile int target;

/* Keep replacing the descriptor target, which never is closed. */
static void *
keep_replacing (void *unused)
{
  int fds[2];
  fds[0] = open ("/dev/null", O_RDWR);
  fds[1] = dup (fds[0]);
  for (int i = 0; ; i++)
    {
      dup2 (fds[i % 2], target);
    }
  return NULL;
}

static bool
replaces_at_once (void)
{
  pthread_t thread;
  struct stat unused;
  double end = now () + 1500;

  target = open ("/dev/null", O_RDWR);
  pthread_create (&thread, NULL, keep_replacing, NULL);
  while (now () < end)
    {
      if (fstat (target, &unused) < 0)
	{
	  return false;
	}
    }
  return true;
}

/* Connect two TCP sockets with small buffers. */
static void
connect_pair (int pair[2])
{
  int size = 16384, listener = socket (AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in address = { .sin_family = AF_INET };
  struct sockaddr *a = (struct sockaddr *) &address;
  socklen_t length = sizeof address;

  address.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  bind (listener, a, length);
  getsockname (listener, a, &length);
  setsockopt (listener, SOL_SOCKET, SO_RCVBUF, &size, sizeof size);
  listen (listener, 1);
  pair[0] = socket (AF_INET, SOCK_STREAM, 0);
  setsockopt (pair[0], SOL_SOCKET, SO_SNDBUF, &size, sizeof size);
  connect (pair[0], a, length);
  pair[1] = accept (listener, NULL, NULL);
  close (listener);
}

static int tcp[2];

/* What sends_in_order() sends: each number is that of its position. */
static int numbers[1 << 20];

/* Read numbers from tcp[1] until the end, but start late.  Return NULL if all
   were right, and if there were *(ssize_t *) sent bytes. */
static void *
read_late (void *sent)
{
  static int buffer[16384];
  size_t bytes = 0, wrong = 0;
  ssize_t n;

  usleep (300000);
  while ((n = read (tcp[1], (char *) buffer + bytes % sizeof buffer,
		    sizeof buffer - bytes % sizeof buffer)) > 0)
    {
      for (size_t i = bytes / 4; i < (bytes + n) / 4; i++)
	{
	  wrong += buffer[i % 16384] != (int) i;
	}
      bytes += n;
    }
  return wrong || bytes != *(ssize_t *) sent ? sent : NULL;
}

static bool
sends_in_order (void)
{
  struct timeval timeout = { 0, 200000 };
  static volatile ssize_t sent;
  pthread_t thread;
  void *wrong;

  for (int i = 0; i < 1 << 20; i++)
    {
      numbers[i] = i;
    }
  connect_pair (tcp);
  setsockopt (tcp[0], SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
  pthread_create (&thread, NULL, read_late, (void *) &sent);
  sent = send (tcp[0], numbers, sizeof numbers, 0);
  close (tcp[0]);
  pthread_join (thread, &wrong);
  return !wrong;
}

static bool
lingers_as_told (void)
{
  static char data[65536];
  struct linger linger = { 1, 1 };

  connect_pair (tcp);
  setsockopt (tcp[0], SOL_SOCKET, SO_LINGER, &linger, sizeof linger);
  while (send (tcp[0], data, sizeof data, MSG_DONTWAIT) > 0)
    {
    }
  double begin = now ();
  return close (tcp[0]) == 0 && now () - begin >= 900;
}

static struct sockaddr_un server_name = { AF_UNIX };

static int
listen_unix (void)
{
  int listener = socket (AF_UNIX, SOCK_STREAM, 0);
  snprintf (server_name.sun_path, sizeof server_name.sun_path,
	    "/tmp/test-pty-%d", (int) getpid ());
  bind (listener, (struct sockaddr *) &server_name, sizeof server_name);
  listen (listener, 1);
  return listener;
}

/* Return NULL if it works. */
static void *
connect_unix (void *client)
{
  int fd = *(int *) client;
  return connect (fd, (struct sockaddr *) &server_name, sizeof server_name)
	 ? client : NULL;
}

static int shared[2];

static volatile bool taking;

/* Look for events of shared[0] all the time. */
static void *
take_events (void *unused)
{
  struct pollfd p = { shared[0], POLLOUT };
  for (;;)
    {
      poll (&p, 1, 0);
      taking = true;
    }
  return NULL;
}

/* Look at a socket while another thread waits in connect(). */
static bool
connects_without_lock (void)
{
  pthread_t thread, unused;
  void *failed;
  int listener = listen_unix ();

  shared[0] = socket (AF_UNIX, SOCK_STREAM, 0);
  pthread_create (&thread, NULL, connect_unix, &shared[0]);
  usleep (200000);
  double begin = now ();
  readable (shared[0], 50);
  bool passed = now () - begin < 500;

  pthread_create (&unused, NULL, take_events, NULL);
  while (!taking)
    {
      usleep (1000);
    }
  accept (listener, NULL, NULL);
  pthread_join (thread, &failed);
  unlink (server_name.sun_path);
  return passed && !failed;
}

static bool
accepts_with_flags (void)
{
  pthread_t thread;
  int listener = listen_unix (), client = socket (AF_UNIX, SOCK_STREAM, 0);

  pthread_create (&thread, NULL, connect_unix, &client);
  int fd = accept4 (listener, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
  unlink (server_name.sun_path);
  int flags = fcntl (fd, F_GETFL);
  return flags > 0 && flags & O_NONBLOCK && fcntl (fd, F_GETFD) == FD_CLOEXEC;
}

/* Let a child call connect(), and end before the server accepts. */
static bool
connects_in_child (void)
{
  char c;
  int status;
  int listener = listen_unix (), socket0 = socket (AF_UNIX, SOCK_STREAM, 0);
  int client = dup (socket0);

  /* It isn't connected yet. */
  if (recv (client, &c, 1, MSG_DONTWAIT) >= 0 || errno != EINVAL)
    return false;

  pid_t pid = fork ();
  if (!pid)
    {
      fcntl (socket0, F_SETFL, O_NONBLOCK);
      _exit (connect_unix (&socket0) == NULL || errno != EINPROGRESS);
    }
  if (waitpid (pid, &status, 0) != pid || status != 0)
    return false;
  close (socket0);
  int fd = accept (listener, NULL, NULL);
  struct ucred server;
  socklen_t size = sizeof server;
  write (fd, "x", 1);
  unlink (server_name.sun_path);
  return read (client, &c, 1) == 1 && c == 'x'
	 && getsockopt (client, SOL_SOCKET, SO_PEERCRED, &server, &size) == 0
	 && server.pid == getpid () && server.uid == geteuid ();
}

static volatile bool wanted;

/* Send a byte to shared[0] whenever it is wanted. */
static void *
send_wanted (void *unused)
{
  for (;;)
    {
      if (wanted)
	{
	  wanted = false;
	  write (shared[1], "x", 1);
	}
    }
  return NULL;
}

static bool
misses_nothing (void)
{
  pthread_t threads[2];
  double end = now () + 2000;

  socketpair (AF_UNIX, SOCK_STREAM, 0, shared);
  pthread_create (&threads[0], NULL, take_events, NULL);
  pthread_create (&threads[1], NULL, send_wanted, NULL);
  while (now () < end)
    {
      char c;
      wanted = true;
      if (!readable (shared[0], 2000) || read (shared[0], &c, 1) != 1)
	{
	  return false;
	}
    }
  return true;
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
  check_native (select_and_run_native, false,
		"a Windows program gets keyboard input after select()");
  check_native (cancel_and_run_native, false,
		"a Windows program gets keyboard input after a cancelled read()");
  check_native (jump_and_run_native, false,
		"a Windows program gets keyboard input after siglongjmp()");
  check_native (run_native, true,
		"a Windows program gets keys typed while it starts");
  check_close (1, "a terminal can close during a flood of output");
  check_close (2, "both processes of a terminal can close during a flood");
  check_replace ();
  run_check (notices_not_open, 3000,
	     "poll() returns if a descriptor isn't open");
  pipe (fds);
  check_close_one (fds, "poll() tells which pipe another thread closed");
  socketpair (AF_UNIX, SOCK_STREAM, 0, fds);
  check_close_one (fds, "poll() tells which socket another thread closed");
  check_recv ();
  check_close_while_used ();
  run_check (notices_full, 3000,
	     "write() and poll() know that a FIFO or a pty is full");
  run_check (polls_like_linux, 3000,
	     "poll() notices a hangup, and ppoll() waits for 0.3 ms");
  run_check (keeps_no_handles, 10000,
	     "openpty() and system() don't leave handles open");
  run_check (survives_invalid_pointer, 3000,
	     "an invalid pointer doesn't lock the terminal");
  run_check (replaces_at_once, 5000,
	     "dup2() doesn't close the descriptor first");
  run_check (keeps_lock, 3000, "close() and dup2() don't drop flock() locks");
  run_check (sends_in_order, 5000, "send() loses nothing after a timeout");
  run_check (lingers_as_told, 2000, "close() ends after SO_LINGER's time");
  run_check (connects_without_lock, 3000,
	     "a socket can be used while connect() waits");
  run_check (accepts_with_flags, 3000, "accept4() doesn't ignore its flags");
  run_check (connects_in_child, 3000,
	     "a child can connect a socket of its parent");
  run_check (misses_nothing, 5000,
	     "poll() notices data if another thread uses the socket");
  return all_passed ? 0 : 1;
}
