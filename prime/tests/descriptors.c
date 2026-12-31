/* descriptors.c: the descriptor table, also while several threads change it,
   and what programs that are started get of it */

#include "test.h"
#include "descriptors.h"
#include <dirent.h>
#include <netinet/in.h>
#include <pty.h>
#include <spawn.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/timerfd.h>
#include <termios.h>
#ifdef __CYGWIN__
#include <io.h>
#include <process.h>
#endif

static int
open_null (void)
{
  int fd = open ("/dev/null", O_RDWR);
  CHECK (fd >= 0);
  return fd;
}

static bool
is_open (int fd)
{
  return fcntl (fd, F_GETFD) >= 0;
}

/*** The limits of the table ***/

/* Use up all descriptors, and return the last one. */
static int
fill_table (void)
{
#ifndef __CYGWIN__
  /* On Cygwin, the limit is fixed. */
  struct rlimit limit = { 100, 100 };
  CHECK (setrlimit (RLIMIT_NOFILE, &limit) == 0);
#endif
  int last = open_null (), fd;
  while ((fd = dup (last)) >= 0)
    {
      last = fd;
    }
  CHECK (errno == EMFILE);
  CHECK (last == sysconf (_SC_OPEN_MAX) - 1);
  return last;
}

/* Use up all descriptors again, and return how many were free. */
static int
refill_table (void)
{
  int count = 0;
  while (dup (50) >= 0)
    {
      count++;
    }
  CHECK (errno == EMFILE);
  return count;
}

FIX (full_table, 60, "without a free descriptor, all calls fail with EMFILE")
{
  int last = fill_table (), fds[2] = { -2, -2 }, master, slave;

  CHECK (fails (open ("/dev/null", O_RDONLY), EMFILE));
  CHECK (fails (fcntl (last, F_DUPFD, 0), EMFILE));
  CHECK (fails (fcntl (last, F_DUPFD, last), EMFILE));
  CHECK (fails (fcntl (last, F_DUPFD_CLOEXEC, 5), EMFILE));
  CHECK (fails (pipe (fds), EMFILE));
  CHECK (fails (pipe2 (fds, O_NONBLOCK), EMFILE));
  CHECK (fails (socket (AF_UNIX, SOCK_STREAM, 0), EMFILE));
  CHECK (fails (socketpair (AF_UNIX, SOCK_STREAM, 0, fds), EMFILE));
  CHECK (fds[0] == -2 && fds[1] == -2);
  CHECK (fails (timerfd_create (CLOCK_MONOTONIC, 0), EMFILE));
  CHECK (openpty (&master, &slave, NULL, NULL, NULL) == -1);
  CHECK (!opendir ("/") && errno == EMFILE);
  CHECK (!popen (":", "r") && errno == EMFILE);

  /* Replacing one doesn't need another one. */
  CHECK (dup2 (last, last - 1) == last - 1);
  CHECK (close (last) == 0);
  check_unlocked ();
  CHECK (open_null () == last);
}

FIX (one_free_descriptor, 60, "pipe() needs two descriptors, or takes none")
{
  int last = fill_table (), fds[2];

  CHECK (close (last - 5) == 0);
  CHECK (fails (pipe (fds), EMFILE));
  CHECK (fails (pipe2 (fds, O_CLOEXEC), EMFILE));
  CHECK (fails (socketpair (AF_UNIX, SOCK_STREAM, 0, fds), EMFILE));
  CHECK (!is_open (last - 5));
  CHECK (close (last) == 0);
  CHECK (pipe (fds) == 0);
  CHECK (fds[0] == last - 5 && fds[1] == last);
}

/* popen() moves its pipe away from the descriptors 0 to 2 while it starts the
   shell.  Linux doesn't have to, so it needs fewer. */
FIX (popen_needs_space, 60, "if popen() lacks descriptors, it keeps none")
{
  static const int sets[][5] = {
    { 60, -1 }, { 60, 61, -1 }, { 0, 1, -1 }, { 0, 60, -1 }, { 1, 60, -1 },
    { 0, 1, 60, -1 }, { 0, 1, 60, 61, -1 } };
  int failed = 0;

  fill_table ();
  for (size_t i = 0; i < 2 * COUNT_OF (sets); i++)
    {
      const int *set = sets[i / 2];
      bool reading = i % 2;
      int count;
      for (count = 0; set[count] >= 0; count++)
	{
	  CHECK (close (set[count]) == 0);
	}
      FILE *program = popen (reading ? "exit 3" : "read x; exit 3",
			     reading ? "r" : "w");
      if (program)
	{
	  CHECK (WEXITSTATUS (pclose (program)) == 3);
	}
      else
	{
	  CHECK (errno == EMFILE);
	  failed++;
	}
      CHECK (refill_table () == count);
    }
  CHECK (failed > 0 && failed < (int) COUNT_OF (sets) * 2);
  CHECK (close (60) == 0);
  check_unlocked ();
}

FIX (invalid_numbers, 60, "calls with an invalid descriptor fail with EBADF")
{
  int fd = open_null (), closed = dup (fd), limit = sysconf (_SC_OPEN_MAX);
  const int invalid[] = { -1, INT_MIN, limit, INT_MAX };

  CHECK (close (closed) == 0);
  for (size_t i = 0; i < COUNT_OF (invalid); i++)
    {
      CHECK (fails (dup2 (fd, invalid[i]), EBADF));
      CHECK (fails (dup3 (fd, invalid[i], 0), EBADF));
      CHECK (fails (dup2 (invalid[i], fd), EBADF));
      CHECK (fails (dup (invalid[i]), EBADF));
      CHECK (fails (close (invalid[i]), EBADF));
      CHECK (fails (fcntl (fd, F_DUPFD, invalid[i]), EINVAL));
    }
  CHECK (fails (dup (closed), EBADF));
  CHECK (fails (dup2 (closed, fd), EBADF));
  CHECK (fails (dup3 (closed, fd, O_CLOEXEC), EBADF));
  CHECK (fails (dup2 (closed, closed), EBADF));
  CHECK (fails (fcntl (closed, F_DUPFD, 0), EBADF));
  CHECK (fails (close (closed), EBADF));
  CHECK (fails (dup3 (fd, fd, 0), EINVAL));
  CHECK (dup2 (fd, fd) == fd);

  /* None of that did anything. */
  CHECK (write (fd, "x", 1) == 1);
  CHECK (dup (fd) == closed);
  check_unlocked ();
}

TEST (highest_number, 60, "dup2() and F_DUPFD can use the highest descriptor")
{
  int fd = open_null (), last = sysconf (_SC_OPEN_MAX) - 1;

  CHECK (dup2 (fd, last) == last);
  CHECK (write (last, "x", 1) == 1);
  CHECK (fcntl (fd, F_DUPFD, last - 1) == last - 1);
  CHECK (close (last) == 0);
  CHECK (fcntl (fd, F_DUPFD_CLOEXEC, last) == last);
  CHECK (fcntl (last, F_GETFD) == FD_CLOEXEC);
  CHECK (dup (fd) == fd + 1);
}

FIX (invalid_pointers, 60, "pipe(), socketpair(), popen() check arguments")
{
  int next = dup (0), fds[2];
  CHECK (close (next) == 0);

  CHECK (fails (pipe (invalid), EFAULT));
  CHECK (fails (pipe2 (invalid, O_CLOEXEC), EFAULT));
  CHECK (fails (socketpair (AF_UNIX, SOCK_STREAM, 0, invalid), EFAULT));
  /* Only the second number doesn't fit. */
  size_t size = getpagesize ();
  char *memory = mmap (NULL, 2 * size, PROT_READ | PROT_WRITE,
		       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK (memory != MAP_FAILED);
  CHECK (munmap (memory + size, size) == 0);
  CHECK (fails (pipe ((int *) (memory + size) - 1), EFAULT));
  CHECK (!popen (":", "rw") && errno == EINVAL);
  CHECK (!popen (":", "") && errno == EINVAL);

  check_unlocked ();
  CHECK (pipe (fds) == 0);
  CHECK (fds[0] == next && fds[1] == next + 1);
}

/*** dup2(), dup3(), close_range() ***/

#ifdef __CYGWIN__
TEST (standard_handles, 20, "Windows programs can use a new descriptor 0 or 1")
{
  int fds[2];
  CHECK (close (0) == 0 && close (1) == 0);
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (fds[0] == 0 && fds[1] == 1);
  CHECK (GetStdHandle (STD_INPUT_HANDLE) == (HANDLE) get_osfhandle (0));
  CHECK (GetStdHandle (STD_OUTPUT_HANDLE) == (HANDLE) get_osfhandle (1));
}
#endif

FIX (dup3_flags, 60, "dup3() only accepts the flag O_CLOEXEC")
{
  static const int invalid[] = {
    O_EXCL, O_EXCL | O_CLOEXEC, O_NONBLOCK, O_APPEND, FD_CLOEXEC, -1 };
  int fd = open_null (), closed = dup (fd);

  CHECK (close (closed) == 0);
  for (size_t i = 0; i < COUNT_OF (invalid); i++)
    {
      CHECK (fails (dup3 (fd, closed, invalid[i]), EINVAL));
      CHECK (!is_open (closed));
    }
  CHECK (dup3 (fd, closed, O_CLOEXEC) == closed);
  CHECK (fcntl (closed, F_GETFD) == FD_CLOEXEC);
}

FIX (dup3_unlocks, 20, "after invalid flags for dup3(), other threads go on")
{
  int fd = open_null ();
  CHECK (fails (dup3 (fd, fd + 1, O_NONBLOCK), EINVAL));
  check_unlocked ();
  CHECK (fails (dup3 (fd, fd + 1, O_EXCL | O_NONBLOCK), EINVAL));
  check_unlocked ();
}

static void *
dup_cancelled (void *unused)
{
  int fd = open_null (), old = dup (fd);
  CHECK (pthread_cancel (pthread_self ()) == 0);
  CHECK (dup2 (fd, old) == old);
  CHECK (dup3 (fd, old, O_CLOEXEC) == old);
  pthread_testcancel ();
  CHECK (!"cancelled");
  return unused;
}

FIX (dup2_cancelled, 20, "dup2() finishes even if the thread is cancelled")
{
  void *result;
  pthread_t thread = start_thread (dup_cancelled, NULL);
  CHECK (pthread_join (thread, &result) == 0);
  CHECK (result == PTHREAD_CANCELED);
  check_unlocked ();
}

static volatile bool started;

static void *
open_fifo (void *fd)
{
  started = true;
  *(int *) fd = open ("fifo", O_RDONLY);
  return NULL;
}

/* The descriptors of a terminal have the same handles, so dup2() must not close
   any if it fails. */
FIX (dup2_busy, 60, "dup2() fails if open() is about to use the target")
{
  int master, slave, reader = -1;
  char c;

  CHECK (mkfifo ("fifo", 0600) == 0);
  CHECK (openpty (&master, &slave, NULL, NULL, NULL) == 0);
  int next = dup (slave);
  CHECK (close (next) == 0);
  pthread_t thread = start_thread (open_fifo, &reader);
  while (!started)
    {
      sleep_ms (1);
    }
  sleep_ms (200);
  CHECK (fails (dup2 (slave, next), EBUSY));
  CHECK (fails (dup3 (slave, next, O_CLOEXEC), EBUSY));
  CHECK (write (slave, "x", 1) == 1);
  CHECK (read (master, &c, 1) == 1 && c == 'x');

  /* open() gets the descriptor nevertheless. */
  int writer = open ("fifo", O_WRONLY);
  CHECK (ends (thread, 10000));
  CHECK (reader == next);
  CHECK (write (writer, "y", 1) == 1);
  CHECK (read (reader, &c, 1) == 1 && c == 'y');
}

TEST (replaced_is_closed, 60, "what dup2() etc. replace is closed at once")
{
  for (int way = 0; way < WAYS; way++)
    {
      int fds[2], master, slave;
      char c;
      CHECK (pipe (fds) == 0);
      int copy = dup (fds[1]);
      drop (fds[1], way);
      CHECK (!readable (fds[0], 0));
      drop (copy, way);
      CHECK (poll_one (fds[0], POLLIN, 10000));
      CHECK (read (fds[0], &c, 1) == 0);

      CHECK (openpty (&master, &slave, NULL, NULL, NULL) == 0);
      copy = dup (slave);
      drop (slave, way);
      CHECK (write (copy, "x", 1) == 1);
      drop (copy, way);
      CHECK (read (master, &c, 1) == 1);
      CHECK (poll_one (master, POLLIN, 10000));
      CHECK (read (master, &c, 1) <= 0);
    }
}

TEST (close_range, 60, "close_range() closes exactly the descriptors given")
{
  int fd = open_null ();

  for (int i = 20; i < 30; i++)
    {
      CHECK (dup2 (fd, i) == i);
    }
  CHECK (fails (close_range (25, 24, 0), EINVAL));
  CHECK (fails (close_range (20, 30, 1 << 30), EINVAL));
  CHECK (close_range (21, 22, 0) == 0);
  CHECK (close_range (24, 25, CLOSE_RANGE_CLOEXEC) == 0);
  CHECK (close_range (28, UINT_MAX, 0) == 0);
  CHECK (close_range (UINT_MAX - 1, UINT_MAX, 0) == 0);
  for (int i = 20; i < 30; i++)
    {
      int flags = i == 21 || i == 22 || i >= 28 ? -1
		  : i == 24 || i == 25 ? FD_CLOEXEC : 0;
      CHECK (fcntl (i, F_GETFD) == flags);
    }
  CHECK (write (fd, "x", 1) == 1);
  check_unlocked ();
}

/*** Several threads ***/

static volatile int target;
static volatile bool stop;

/* Keep replacing the target with the two descriptors. */
static void *
keep_replacing (void *fds)
{
  for (int i = 0; !stop; i++)
    {
      CHECK (dup2 (((int *) fds)[i % 2], target) == target);
    }
  return NULL;
}

FIX (dup2_atomic, 60, "a descriptor is always open while dup2() replaces it")
{
  int fds[3][2];

  fds[0][0] = open_null ();
  fds[0][1] = open_null ();
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds[1]) == 0);
  CHECK (openpty (&fds[2][0], &fds[2][1], NULL, NULL, NULL) == 0);
  for (int i = 0; i < 3; i++)
    {
      stop = false;
      target = dup (fds[i][0]);
      pthread_t thread = start_thread (keep_replacing, fds[i]);
      for (double end = now () + 700; now () < end; )
	{
	  struct stat unused;
	  CHECK (fstat (target, &unused) == 0);
	  CHECK (fcntl (target, F_GETFL) >= 0);
	}
      stop = true;
      CHECK (ends (thread, 10000));
    }
}

/* System calls that threads make while others close the descriptor.  Each of
   them may fail, but not with EFAULT, as all pointers are valid. */

static void
use_read (int fd)
{
  char c[100];
  read (fd, c, sizeof c);
}

static void
use_write (int fd)
{
  write (fd, "x", 1);
}

static void
use_fstat (int fd)
{
  struct stat s;
  fstat (fd, &s);
}

static void
use_lseek (int fd)
{
  lseek (fd, 0, SEEK_SET);
}

static void
use_fcntl (int fd)
{
  fcntl (fd, F_GETFL);
  fcntl (fd, F_SETFD, FD_CLOEXEC);
}

static void
use_termios (int fd)
{
  struct termios t;
  int size;
  if (tcgetattr (fd, &t) == 0)
    {
      tcsetattr (fd, TCSANOW, &t);
    }
  ioctl (fd, FIONREAD, &size);
}

static void
use_dup (int fd)
{
  int copy = dup (fd);
  if (copy >= 0)
    {
      close (copy);
    }
}

static void (*const uses[]) (int) = {
  use_read, use_write, use_fstat, use_lseek, use_fcntl, use_termios, use_dup };

static void *
keep_using (void *use)
{
  while (!stop)
    {
      errno = 0;
      ((void (*) (int)) use) (target);
      CHECK (errno != EFAULT);
    }
  return NULL;
}

/* Let threads use a descriptor, while this one keeps closing and reopening it.
   Half of the time, it replaces it first.

   Windows gives the number of a closed handle to the next object at once, so
   a thread that has just looked it up can use another object instead.  So all
   files must be of the same kind, and must leave out what does harm then. */
static void
close_while_used (int (*reopen) (void), void (*left_out) (int))
{
  pthread_t threads[COUNT_OF (uses)];
  int count = 0;

  signal (SIGPIPE, SIG_IGN);
  target = reopen ();
  CHECK (target >= 0);
  for (size_t i = 0; i < COUNT_OF (uses); i++)
    {
      if (uses[i] != left_out)
	{
	  threads[count++] = start_thread (keep_using, (void *) uses[i]);
	}
    }
  for (double end = now () + 2000; now () < end; )
    {
      int fd = reopen ();
      CHECK (fd >= 0);
      spin_ms (rand () % 100 / 1e3);
      if (rand () % 2)
	{
	  CHECK (dup2 (fd, target) == target);
	  CHECK (close (fd) == 0);
	  fd = reopen ();
	  CHECK (fd >= 0);
	}
      CHECK (close (target) == 0);
      target = fd;
    }
  stop = true;
  for (int i = 0; i < count; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
  check_unlocked ();
}

static int
reopen_file (void)
{
  return open ("file", O_RDWR | O_CREAT, 0700);
}

RARE (close_used_file, 60, "a file can be closed while threads use it")
{
  close_while_used (reopen_file, NULL);
}

static int
reopen_pipe (void)
{
  static int other_end = -1;
  int fds[2], end = rand () % 2;
  CHECK (other_end < 0 || close (other_end) == 0);
  CHECK (pipe2 (fds, O_NONBLOCK) == 0);
  other_end = fds[!end];
  return fds[end];
}

/* On Cygwin, read() could wait for the data of a new pipe forever. */
RARE (close_used_pipe, 60, "a pipe can be closed while threads use it")
{
  close_while_used (reopen_pipe, use_read);
}

static int
reopen_signalfd (void)
{
  sigset_t signals;
  sigemptyset (&signals);
  sigaddset (&signals, SIGUSR1);
  return signalfd (-1, &signals, SFD_NONBLOCK);
}

RARE (close_used_signalfd, 60, "a signalfd can be closed while threads use it")
{
  close_while_used (reopen_signalfd, NULL);
}

static char slave_name[50];

static void
use_tcgetattr (int fd)
{
  struct termios t;
  CHECK (tcgetattr (fd, &t) == 0);
}

/* tcgetattr() looks at all descriptors, not only at its own. */
TEST (tcgetattr_among_others, 60, "tcgetattr() works while others are closed")
{
  enum { THREADS = 8, FDS = 30 };
  int master, slave, fds[FDS];
  pthread_t threads[THREADS];

  CHECK (openpty (&master, &slave, NULL, NULL, NULL) == 0);
  /* It looks for the master, and would stop there. */
  CHECK (dup2 (master, 200) == 200);
  CHECK (close (master) == 0);
  target = slave;
  for (int i = 0; i < THREADS; i++)
    {
      threads[i] = start_thread (keep_using, (void *) use_tcgetattr);
    }
  for (double end = now () + 1000; now () < end; )
    {
      for (int i = 0; i < FDS; i++)
	{
	  fds[i] = open_null ();
	}
      for (int i = 0; i < FDS; i++)
	{
	  CHECK (close (fds[i]) == 0);
	}
    }
  stop = true;
  for (int i = 0; i < THREADS; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

static void
make_pipes (void)
{
  int fds[2], copies[3];
  CHECK (pipe (fds) == 0);
  copies[0] = dup (fds[0]);
  copies[1] = fcntl (fds[1], F_DUPFD_CLOEXEC, 0);
  copies[2] = open_null ();
  for (int way = 0; way < 3; way++)
    {
      drop (copies[way], way);
    }
  CHECK (close_range (fds[0], fds[1], 0) == 0);
}

/* Look at the open files of the parent again and again, and at the pipe that is
   its descriptor 100. */
static void
look_at_parent (void *unused)
{
  (void) unused;
  for (double end = now () + 1500; now () < end; )
    {
      char name[100];
      struct dirent *entry;
      bool found = false;
      sprintf (name, "/proc/%d/fd", (int) getppid ());
      DIR *directory = opendir (name);
      CHECK (directory);
      while ((entry = readdir (directory)))
	{
	  found = found || strcmp (entry->d_name, "100") == 0;
	}
      CHECK (closedir (directory) == 0);
      CHECK (found);
      strcat (name, "/100");
      int fd = open (name, O_RDONLY);
      CHECK (fd >= 0);
      CHECK (close (fd) == 0);
    }
}

TEST (proc_fd, 60, "others can look at the open files while they change")
{
  int fds[2], status;
  CHECK (pipe (fds) == 0);
  CHECK (dup2 (fds[0], 100) == 100);
  pid_t pid = start_child (look_at_parent, NULL), res;
  while ((res = waitpid (pid, &status, WNOHANG)) == 0)
    {
      make_pipes ();
    }
  CHECK (res == pid && status == 0);
}

/* Write numbers to a new pipe, and read them again. */
static void *
keep_using_pipes (void *number)
{
  int seen;
  while (!stop)
    {
      int fds[2], copy;
      CHECK (pipe (fds) == 0);
      CHECK (write (fds[1], &number, sizeof seen) == sizeof seen);
      copy = dup (fds[0]);
      CHECK (copy >= 0);
      CHECK (dup2 (copy, fds[1]) == fds[1]);
      CHECK (close (copy) == 0);
      CHECK (read (fds[1], &seen, sizeof seen) == sizeof seen);
      CHECK (seen == (int) (intptr_t) number);
      CHECK (read (fds[0], &seen, sizeof seen) == 0);
      CHECK (close (fds[0]) == 0);
      CHECK (close (fds[1]) == 0);
    }
  return NULL;
}

TEST (threads_open, 60, "threads that open at the same time don't mix files")
{
  pthread_t threads[6];
  for (intptr_t i = 0; i < 6; i++)
    {
      threads[i] = start_thread (keep_using_pipes, (void *) i);
    }
  sleep_ms (1500);
  stop = true;
  for (int i = 0; i < 6; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

/* None of the locks that these threads hold may stay locked in the child. */
TEST (fork_while_used, 60, "fork() works while other threads open and close")
{
  pthread_t threads[4];
  target = open_null ();
  for (int i = 0; i < 4; i++)
    {
      threads[i] = i == 0 ? start_thread (keep_using, (void *) use_fstat)
		   : i == 1 ? start_thread (keep_using, (void *) use_lseek)
		   : start_thread (keep_using_pipes, NULL);
    }
  for (int i = 0; i < 30; i++)
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  use_fstat (target);
	  open_and_close (NULL);
	  CHECK (dup2 (target, 0) == 0);
	  _exit (0);
	}
      CHECK (succeeds (pid));
    }
  stop = true;
  for (int i = 0; i < 4; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

/*** Starting programs ***/

static int
run_exec (const char *command)
{
  int status;
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      execl ("/bin/sh", "sh", "-c", command, NULL);
      _exit (127);
    }
  CHECK (waitpid (pid, &status, 0) == pid);
  return status;
}

static int
run_popen (const char *command)
{
  FILE *program = popen (command, "r");
  CHECK (program);
  return pclose (program);
}

static int
run_posix_spawn (const char *command)
{
  char *argv[] = { "sh", "-c", (char *) command, NULL };
  int status;
  pid_t pid;
  CHECK (posix_spawn (&pid, "/bin/sh", NULL, NULL, argv, environ) == 0);
  CHECK (waitpid (pid, &status, 0) == pid);
  return status;
}

#ifdef __CYGWIN__
static int
run_spawn (const char *command)
{
  return spawnl (_P_WAIT, "/bin/sh", "sh", "-c", command, NULL);
}
#endif

/* What runs a command, and returns its status, like system() */
static const struct
{
  const char *name;
  int (*run) (const char *);
} runners[] = {
  { "fork() and exec()", run_exec },
  { "system()", system },
  { "popen()", run_popen },
  { "posix_spawn()", run_posix_spawn },
#ifdef __CYGWIN__
  { "spawn()", run_spawn },
#endif
};

TEST (close_on_exec, 60, "programs get exactly the files without FD_CLOEXEC")
{
  int fds[2], null = open ("/dev/null", O_RDWR | O_CLOEXEC);
  char command[1000] = ":";

  CHECK (pipe2 (fds, O_CLOEXEC) == 0);
  for (int fd = 20; fd < 24; fd++)
    {
      CHECK (dup2 (null, fd) == fd);
    }
  CHECK (fcntl (null, F_DUPFD, 24) == 24);
  CHECK (fcntl (fds[0], F_DUPFD, 25) == 25);
  CHECK (fcntl (null, F_DUPFD_CLOEXEC, 26) == 26);
  CHECK (dup3 (null, 27, O_CLOEXEC) == 27);
  CHECK (close_range (21, 22, CLOSE_RANGE_CLOEXEC) == 0);
  CHECK (fcntl (24, F_SETFD, FD_CLOEXEC) == 0);
  CHECK (fcntl (24, F_SETFD, 0) == 0);
  CHECK (dup3 (null, 28, O_CLOEXEC) == 28);
  CHECK (dup2 (null, 28) == 28);

  for (int fd = 3; fd < 30; fd++)
    {
      bool open = fd == 20 || (fd >= 23 && fd <= 25) || fd == 28;
      if (fd <= fds[1] || fd >= 20)
	{
	  sprintf (command + strlen (command),
		   " && %s [ -L /proc/self/fd/%d ]", open ? "" : "!", fd);
	}
    }
  for (size_t i = 0; i < COUNT_OF (runners); i++)
    {
      CHECK_CASE (runners[i].name, runners[i].run (command) == 0);
    }
}

static void
open_file_twice (int fds[2])
{
  CHECK ((fds[1] = creat ("file", 0600)) >= 0);
  CHECK ((fds[0] = open ("file", O_RDONLY)) >= 0);
}

static void
open_pipe (int fds[2])
{
  CHECK (pipe (fds) == 0);
}

static void
open_both_fifo_ends (int fds[2])
{
  CHECK (mkfifo ("fifo", 0600) == 0);
  CHECK ((fds[0] = open ("fifo", O_RDONLY | O_NONBLOCK)) >= 0);
  CHECK ((fds[1] = open ("fifo", O_WRONLY)) >= 0);
  set_nonblocking (fds[0], false);
  CHECK (unlink ("fifo") == 0);
}

static void
open_pty (int fds[2])
{
  CHECK (openpty (&fds[1], &fds[0], NULL, NULL, NULL) == 0);
}

static void
open_pty_backwards (int fds[2])
{
  struct termios t;
  CHECK (openpty (&fds[0], &fds[1], NULL, NULL, NULL) == 0);
  CHECK (tcgetattr (fds[1], &t) == 0);
  cfmakeraw (&t);
  CHECK (tcsetattr (fds[1], TCSANOW, &t) == 0);
}

static void
open_sockets (int fds[2])
{
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
}

static void
open_datagram_sockets (int fds[2])
{
  CHECK (socketpair (AF_UNIX, SOCK_DGRAM, 0, fds) == 0);
}

static void
open_tcp (int fds[2])
{
  struct sockaddr_in address = { .sin_family = AF_INET };
  socklen_t size = sizeof address;
  int listener = socket (AF_INET, SOCK_STREAM, 0);
  address.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  CHECK (listener >= 0);
  CHECK (bind (listener, (struct sockaddr *) &address, size) == 0);
  CHECK (listen (listener, 1) == 0);
  CHECK (getsockname (listener, (struct sockaddr *) &address, &size) == 0);
  CHECK ((fds[1] = socket (AF_INET, SOCK_STREAM, 0)) >= 0);
  CHECK (connect (fds[1], (struct sockaddr *) &address, size) == 0);
  CHECK ((fds[0] = accept (listener, NULL, NULL)) >= 0);
  CHECK (close (listener) == 0);
}

/* Ways to open two files such that fds[0] reads what is written to fds[1] */
static const struct
{
  const char *name;
  void (*open) (int fds[2]);
} connections[] = {
  { "file", open_file_twice },
  { "pipe", open_pipe },
  { "FIFO", open_both_fifo_ends },
  { "pty", open_pty },
  { "pty, from slave to master", open_pty_backwards },
  { "Unix sockets", open_sockets },
  { "Unix datagram sockets", open_datagram_sockets },
  { "TCP", open_tcp },
};

/* Move a file to another descriptor, which gets the flag FD_CLOEXEC. */
static int
move_with_flag (int fd, int way)
{
  int moved = way == 0 ? fcntl (fd, F_DUPFD_CLOEXEC, 5)
	      : way == 1 ? dup3 (fd, 9, O_CLOEXEC)
	      : fcntl (fd, F_DUPFD, 5);
  CHECK (moved >= 0 && close (fd) == 0);
  CHECK (fcntl (moved, F_SETFD, FD_CLOEXEC) == 0);
  return moved;
}

/* Send a line to a new process, or from one.
   writes: whether the new process writes it
   execs: whether it is a new program, too */
static void
send_line (const int fds[2], bool writes, bool execs)
{
  char command[50], line[2];
  if (!writes)
    {
      CHECK (write (fds[1], "x\n", 2) == 2);
    }
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0 && execs)
    {
      sprintf (command, writes ? "echo x >&%d" : "[ $(head -c 2 <&%d) = x ]",
	       fds[writes]);
      execl ("/bin/sh", "sh", "-c", command, NULL);
      _exit (127);
    }
  if (pid == 0)
    {
      CHECK (writes ? write (fds[1], "x\n", 2) == 2
	     : read (fds[0], line, 2) == 2 && line[0] == 'x');
      _exit (0);
    }
  CHECK (succeeds (pid));
  if (writes)
    {
      CHECK (read (fds[0], line, 2) == 2 && line[0] == 'x');
    }
}

FIX (cleared_close_on_exec, 60,
     "child processes can use files that had FD_CLOEXEC before")
{
  for (size_t i = 0; i < COUNT_OF (connections); i++)
    {
      for (int j = 0; j < 12; j++)
	{
	  int fds[2], end = j % 2, way = j / 4;
	  connections[i].open (fds);
	  fds[end] = move_with_flag (fds[end], way);
	  CHECK (fcntl (fds[end], F_SETFD, 0) == 0);
	  /* The name is only shown if this fails. */
	  pid_t pid = fork ();
	  CHECK_CASE (connections[i].name, pid >= 0);
	  if (pid == 0)
	    {
	      send_line (fds, end, j % 4 / 2);
	      _exit (0);
	    }
	  CHECK_CASE (connections[i].name, succeeds (pid));
	  CHECK (close (fds[0]) == 0 && close (fds[1]) == 0);
	}
    }
}

/* Write to a program or read from it, and return whether that works.  A pipe
   would get the descriptors fds now. */
static bool
popen_works (bool writing, const int fds[2])
{
  char line[10] = "";
  FILE *program = writing ? popen ("read x && [ $x = hello ]", "w")
			  : popen ("echo hello", "r");
  if (!program || fileno (program) != fds[writing])
    {
      return false;
    }
  bool passed = writing
		? fputs ("hello\n", program) >= 0
		: fgets (line, sizeof line, program)
		  && strcmp (line, "hello\n") == 0;
  return pclose (program) == 0 && passed && !is_open (fds[writing]);
}

/* popen() moves the pipe if it got one of these descriptors. */
TEST (popen_without_stdio, 60, "popen() works if descriptors 0 to 2 are closed")
{
  static const char *const names[] = {
    "", "0", "1", "0, 1", "2", "0, 2", "1, 2", "0, 1, 2" };
  int copies[3];

  for (int i = 0; i < 3; i++)
    {
      copies[i] = fcntl (i, F_DUPFD_CLOEXEC, 20);
      CHECK (copies[i] >= 0);
    }
  for (int set = 0; set < 8; set++)
    {
      int fds[2];
      for (int i = 0; i < 3; i++)
	{
	  CHECK (!(set & 1 << i) || close (i) == 0);
	}
      bool passed = pipe (fds) == 0 && close (fds[0]) == 0
		    && close (fds[1]) == 0 && popen_works (false, fds)
		    && popen_works (true, fds);
      for (int i = 0; i < 3; i++)
	{
	  dup2 (copies[i], i);
	}
      CHECK_CASE (names[set], passed);
    }
}

static void *
poll_forever (void *fd)
{
  poll_one ((intptr_t) fd, POLLIN, -1);
  pause ();
  return NULL;
}

/* Let threads poll things that never are ready. */
static void
start_polling (void)
{
  enum { COUNT = 5 };
  int fds[COUNT + 1];		/* The last one is the end to write to. */

  CHECK (openpty (&fds[0], &fds[1], NULL, NULL, NULL) == 0);
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, &fds[2]) == 0);
  CHECK (pipe (&fds[4]) == 0);
  for (int i = 0; i < COUNT; i++)
    {
      start_thread (poll_forever, (void *) (intptr_t) fds[i]);
    }
  sleep_ms (100);
}

TEST (exec_while_polling, 60, "exec() works while other threads wait in poll()")
{
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      start_polling ();
      execl ("/bin/sh", "sh", "-c", "exit 0", NULL);
      _exit (1);
    }
  CHECK (succeeds (pid));
}

RARE (popen_moves_used, 60, "popen() can move a pipe while threads look at it")
{
  int fds[2];
  pthread_t threads[3];

  CHECK (close (0) == 0);
  CHECK (pipe (fds) == 0);
  CHECK (close (fds[0]) == 0 && close (fds[1]) == 0);
  target = fds[0];
  threads[0] = start_thread (keep_using, (void *) use_fstat);
  threads[1] = start_thread (keep_using, (void *) use_fstat);
  threads[2] = start_thread (keep_using, (void *) use_lseek);
  for (double end = now () + 2000; now () < end; )
    {
      CHECK (popen_works (false, fds) && popen_works (true, fds));
    }
  stop = true;
  for (int i = 0; i < 3; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

static void
open_orphaned_slave (void *slave)
{
  CHECK (close (*(int *) slave) == 0);
  for (int i = 0; i < 3; i++)
    {
      CHECK (open (slave_name, O_RDWR | O_NOCTTY) == -1);
    }
  check_unlocked ();
}

TEST (orphaned_slave, 60, "a slave can't be opened after closing the master")
{
  int master, slave;
  CHECK (openpty (&master, &slave, slave_name, NULL, NULL) == 0);
  CHECK (close (master) == 0);
  CHECK (succeeds (start_child (open_orphaned_slave, &slave)));
}

/* A process keeps its terminal if it closes all descriptors of it. */
TEST (controlling_terminal, 60, "a process keeps its terminal until setsid()")
{
  int master, slave;
  struct stat s;

  CHECK (fails (open ("/dev/tty", O_RDWR), ENXIO));
  CHECK (openpty (&master, &slave, slave_name, NULL, NULL) == 0);
  CHECK (close (slave) == 0);
  CHECK (stat (slave_name, &s) == 0 && S_ISCHR (s.st_mode));
  slave = open (slave_name, O_RDWR);
  CHECK (slave >= 0 && close (slave) == 0);
  CHECK (stat (slave_name, &s) == 0);
  for (int i = 0; i < 3; i++)
    {
      CHECK (close (open ("/dev/tty", O_RDWR)) == 0);
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  CHECK (close (open ("/dev/tty", O_RDWR)) == 0);
	  CHECK (setsid () == getpid ());
	  CHECK (fails (open ("/dev/tty", O_RDWR), ENXIO));
	  _exit (0);
	}
      CHECK (succeeds (pid));
    }
}

#ifdef __CYGWIN__

/* Run a program in a process of its own, and return the number it prints.
   mode: if it is this program, what it should do, see be_program()
   command: a command for cmd.exe, or NULL to run this program */
static int
run_and_read (const char *mode, const char *command)
{
  int fds[2], number;
  CHECK (pipe (fds) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      dup2 (fds[1], 1);
      setenv ("MODE", mode, 1);
      if (command)
	{
	  execl (getenv ("COMSPEC"), "cmd.exe", "/c", command, NULL);
	}
      else
	{
	  execl ("/proc/self/exe", "test", NULL);
	}
      _exit (1);
    }
  CHECK (close (fds[1]) == 0);
  FILE *output = fdopen (fds[0], "r");
  CHECK (output && fscanf (output, "%d", &number) == 1);
  CHECK (fclose (output) == 0);
  CHECK (succeeds (pid));
  return number;
}

/* Return how many milliseconds of CPU time this test has used, with all of its
   processes. */
static double
cpu_time (void)
{
  JOBOBJECT_BASIC_ACCOUNTING_INFORMATION i;
  CHECK (QueryInformationJobObject (NULL, JobObjectBasicAccountingInformation,
				    &i, sizeof i, NULL));
  return (i.TotalUserTime.QuadPart + i.TotalKernelTime.QuadPart) / 1e4;
}

/* What this program does if a test starts it again */
static void __attribute__ ((constructor))
be_program (void)
{
  const char *mode = getenv ("MODE");
  if (mode && strcmp (mode, "count") == 0)
    {
      printf ("%d\n", count_handles ());
      exit (0);
    }
  if (mode && strcmp (mode, "poll") == 0)
    {
      start_polling ();
      setenv ("MODE", "measure", 1);
      execl ("/proc/self/exe", "test", NULL);
      _exit (1);
    }
  if (mode && strcmp (mode, "measure") == 0)
    {
      double before = cpu_time ();
      sleep_ms (1000);
      printf ("%d\n", (int) (cpu_time () - before));
      exit (0);
    }
}

FIX (exec_closes_handles, 60, "new programs get no handles for FD_CLOEXEC")
{
  int before = run_and_read ("count", NULL), first = dup (0);
  for (int i = 0; i < 5; i++)
    {
      int fds[2], master, slave;
      CHECK (pipe (fds) == 0);
      CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
      CHECK (openpty (&master, &slave, NULL, NULL, NULL) == 0);
      CHECK (timerfd_create (CLOCK_MONOTONIC, 0) >= 0);
      CHECK (reopen_file () >= 0);
    }
  CHECK (close_range (first, UINT_MAX, CLOSE_RANGE_CLOEXEC) == 0);
  CHECK (run_and_read ("count", NULL) < before + 5);
}

/* The first Cygwin program, which gets nothing from its parent, asks Windows
   for the groups. */
TEST (gid_from_windows, 60, "Windows can start programs, and getgid() works")
{
  CHECK (run_and_read ("", "id -g") == (int) getgid ());
  CHECK (run_and_read ("", "id -u") == (int) getuid ());
}

/* If a Windows program started the process, exec() keeps the old one until the
   new one ends.  The threads in there have nothing to do anymore. */
TEST (exec_from_windows, 60, "after exec(), threads in poll() use no CPU time")
{
  char path[PATH_MAX] = "", *windows_path;
  CHECK (readlink ("/proc/self/exe", path, sizeof path - 1) > 0);
  windows_path = cygwin_create_path (CCP_POSIX_TO_WIN_A, path);
  CHECK (windows_path);
  CHECK (run_and_read ("poll", windows_path) < 300);
}

/*** What is left behind ***/

/* Return how much of its own heap the DLL has used so far.  It uses what it has
   freed again, so this only grows if something isn't freed. */
static long
dll_heap_size (void)
{
  char *start = (char *) 0x800000000;	/* CYGHEAP_STORAGE_LOW */
  MEMORY_BASIC_INFORMATION m;
  CHECK (VirtualQuery (start, &m, sizeof m) && m.State == MEM_COMMIT);
  char *end = start + m.RegionSize;
  while (end[-1] == 0)
    {
      end--;
    }
  return end - start;
}

/* Return whether a function leaves handles or memory behind each time. */
static bool
leaks (void (*run) (void))
{
  enum { ROUNDS = 10 };
  /* The first times, it can start something that stays. */
  for (int i = 0; i < ROUNDS; i++)
    {
      run ();
    }
  int handles = count_handles ();
  long size = dll_heap_size ();
  for (int i = 0; i < ROUNDS; i++)
    {
      run ();
    }
  handles = count_handles () - handles;
  size = dll_heap_size () - size;
  bool found = handles >= ROUNDS / 2 || size >= ROUNDS / 2 * 500;
  if (found || getenv ("LEAKS"))
    {
      fprintf (stderr, "        after %d times: %d handles and %ld bytes\n",
	       ROUNDS, handles, size);
    }
  return found;
}

static void
make_sockets (void)
{
  int fds[2];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (dup2 (fds[0], fds[1]) == fds[1]);
  CHECK (close (fds[0]) == 0 && close (fds[1]) == 0);
}

static void
make_timers (void)
{
  int timer = timerfd_create (CLOCK_MONOTONIC, 0), fd = reopen_signalfd ();
  CHECK (timer >= 0 && fd >= 0);
  CHECK (dup2 (timer, fd) == fd);
  CHECK (close (timer) == 0 && close (fd) == 0);
}

static void
make_pty (void)
{
  int master, slave;
  CHECK (openpty (&master, &slave, NULL, NULL, NULL) == 0);
  CHECK (dup2 (slave, slave + 1) == slave + 1);
  CHECK (dup2 (master, slave + 2) == slave + 2);
  CHECK (close_range (master, slave + 2, 0) == 0);
}

static void
make_files (void)
{
  int fd = reopen_file (), copy = dup (fd);
  DIR *directory = opendir (".");
  CHECK (directory && closedir (directory) == 0);
  CHECK (ftruncate (fd, 1) == 0);
  void *memory = mmap (NULL, 1, PROT_READ, MAP_SHARED, fd, 0);
  CHECK (memory != MAP_FAILED);
  CHECK (close (fd) == 0 && close (copy) == 0);
  CHECK (munmap (memory, 1) == 0);
}

/* What fails has to clean up, too. */
static void
fail_often (void)
{
  int fd = open_null ();
  CHECK (pipe (invalid) == -1);
  CHECK (open ("missing", O_RDWR) == -1);
  CHECK (dup2 (fd, -1) == -1);
  CHECK (dup2 (50, fd) == -1);
  CHECK (dup3 (fd, fd, 0) == -1);
  CHECK (mmap (NULL, 1, PROT_WRITE, MAP_SHARED, fd, 1) == MAP_FAILED);
  CHECK (close (fd) == 0);
}

static void
fork_and_wait (void)
{
  pid_t pid = fork ();
  if (pid == 0)
    {
      _exit (0);
    }
  CHECK (succeeds (pid));
}

TEST (nothing_leaks, 60, "closed files leave no handles or memory behind")
{
  static const struct
  {
    const char *name;
    void (*run) (void);
  } cases[] = {
    { "pipes", make_pipes }, { "sockets", make_sockets },
    { "timers", make_timers }, { "files", make_files },
    { "fork()", fork_and_wait } };
  for (size_t i = 0; i < COUNT_OF (cases); i++)
    {
      CHECK_CASE (cases[i].name, !leaks (cases[i].run));
    }
}

FIX (failures_leak, 60, "calls that fail leave no handles or memory behind")
{
  CHECK (!leaks (fail_often));
}

FIX (pty_leaks, 60, "a closed pty leaves no handles or memory behind")
{
  CHECK (!leaks (make_pty));
}

static void
make_locks (void)
{
  struct flock all = { .l_type = F_WRLCK };
  for (int i = 0; i < 2; i++)
    {
      int fd = reopen_file (), copy = dup (fd);
      CHECK (i || flock (fd, LOCK_EX) == 0);
      CHECK (fcntl (fd, F_SETLK, &all) == 0);
      CHECK (!i || flock (fd, LOCK_EX) == 0);
      CHECK (close (fd) == 0 && close (copy) == 0);
    }
}

FIX (locks_leak, 60, "ended locks leave no handles or memory behind")
{
  CHECK (!leaks (make_locks));
}

static size_t runner;

static void
run_program (void)
{
  CHECK (runners[runner].run (":") == 0);
}

FIX (programs_leak, 120, "system() etc. leave no handles or memory behind")
{
  for (; runner < COUNT_OF (runners); runner++)
    {
      CHECK_CASE (runners[runner].name, !leaks (run_program));
    }
}

static void
popen_as_stdio (void)
{
  int copies[2] = { dup (0), dup (1) };
  CHECK (close (0) == 0 && close (1) == 0);
  CHECK (run_popen (":") == 0);
  for (int i = 0; i < 2; i++)
    {
      CHECK (dup2 (copies[i], i) == i);
      CHECK (close (copies[i]) == 0);
    }
}

FIX (moved_pipe_leaks, 60, "popen() frees the pipe if it had to move it")
{
  CHECK (!leaks (popen_as_stdio));
}
#endif
