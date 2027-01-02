/* fifo.c: Do FIFOs (named pipes) work, also with several readers?

   On Cygwin, only one of the readers can read at a time, the "owner".  Another
   one that wants to read, or calls poll(), becomes the "pending owner" and
   waits until the owner has passed on its handles of the writers.

   What select() and poll() say about FIFOs is mostly in poll.c.  */

#include "test.h"
#ifdef __CYGWIN__
#include <io.h>
NTSTATUS NTAPI NtSuspendProcess (HANDLE);
NTSTATUS NTAPI NtResumeProcess (HANDLE);
#endif

static void
make_fifo (void)
{
  CHECK (mkfifo ("fifo", 0600) == 0);
}

static int
open_fifo (int flags)
{
  int fd = open ("fifo", flags);
  CHECK (fd >= 0);
  return fd;
}

/* Open both ends.  fds[0] is the one for reading. */
static void
open_both (int fds[2])
{
  fds[0] = open_fifo (O_RDONLY | O_NONBLOCK);
  fds[1] = open_fifo (O_WRONLY);
  set_nonblocking (fds[0], false);
}

static void
write_char (int fd, char c)
{
  CHECK (write (fd, &c, 1) == 1);
}

/* Read one character, or return -1 at the end of the file. */
static int
read_char (int fd)
{
  unsigned char c;
  ssize_t n = read (fd, &c, 1);
  CHECK (n >= 0);
  return n ? c : -1;
}

static void
close_fd (int fd)
{
  CHECK (close (fd) == 0);
}

/* Return whether somebody could sleep for 100 ms since then.  Sleeping can end
   a bit early on Windows, and the machine can be busy. */
static bool
had_to_wait (double begin)
{
  return now () - begin > 70;
}

FIX (umask, 30, "mkfifo() and mknod() respect the umask")
{
  struct stat s;
  umask (027);
  CHECK (mkfifo ("fifo", 0666) == 0);
  CHECK (stat ("fifo", &s) == 0 && (s.st_mode & 07777) == 0640);
  CHECK (mknod ("node", S_IFIFO | 0777, 0) == 0);
  CHECK (stat ("node", &s) == 0 && (s.st_mode & 07777) == 0750);
  CHECK (chmod ("node", 0666) == 0);
  CHECK (stat ("node", &s) == 0 && (s.st_mode & 07777) == 0666);
}

/* Opening */

/* Open the FIFO in 100 ms.  Keep it open, because on Cygwin, open() at the
   other end can miss it if it's closed at once.
   flags: points to an int */
static void
open_later (void *flags)
{
  sleep_ms (100);
  open_fifo (*(int *) flags);
  pause ();
}

TEST (open_waits, 30, "open() waits until somebody opens the other end")
{
  static int modes[] = { O_RDONLY, O_WRONLY };
  make_fifo ();
  for (int i = 0; i < 2; i++)
    {
      double begin = now ();
      pid_t pid = start_child (open_later, &modes[!i]);
      int fd = open_fifo (modes[i]);
      CHECK (had_to_wait (begin));
      CHECK (kill (pid, SIGKILL) == 0 && !succeeds (pid));
      close_fd (fd);
    }
}

TEST (open_nonblocking, 30, "With O_NONBLOCK, open() doesn't wait")
{
  make_fifo ();
  CHECK (open ("fifo", O_WRONLY | O_NONBLOCK) == -1 && errno == ENXIO);
  int reader = open_fifo (O_RDONLY | O_NONBLOCK);
  int writer = open_fifo (O_WRONLY | O_NONBLOCK);
  char c;
  CHECK (read (reader, &c, 1) == -1 && errno == EAGAIN);
  write_char (writer, 'x');
  CHECK (readable (reader, 20000));
  CHECK (read_char (reader) == 'x');
}

TEST (open_interrupted, 30, "A signal ends open()")
{
  make_fifo ();
  for (int i = 0; i < 2; i++)
    {
      set_alarm (count_signal, 0, 100, 100);
      CHECK (open ("fifo", i ? O_RDONLY : O_WRONLY) == -1 && errno == EINTR);
    }
}

TEST (read_write, 30, "A single descriptor can read and write")
{
  make_fifo ();
  int fd = open_fifo (O_RDWR);
  CHECK (poll_one (fd, POLLIN | POLLOUT, 0) == POLLOUT);
  write_char (fd, 'x');
  CHECK (poll_one (fd, POLLIN, -1) == POLLIN);
  CHECK (read_char (fd) == 'x');
  /* As it's a writer, too, there is no hangup, and no end of the file. */
  close_fd (open_fifo (O_WRONLY));
  close_fd (open_fifo (O_RDONLY));
  CHECK (poll_one (fd, POLLIN, 50) == 0);
}

/* Open and close a FIFO of its own, for 2 s. */
static void
keep_opening (void *unused UNUSED)
{
  char name[20];
  snprintf (name, sizeof name, "fifo-%d", (int) getpid ());
  CHECK (mkfifo (name, 0600) == 0);
  for (double end = now () + 2000; now () < end;)
    {
      int fd = open (name, O_RDWR);
      CHECK (fd >= 0);
      close_fd (fd);
    }
}

RARE (open_often, 30, "open() with O_RDWR never hangs")
{
  enum { COUNT = 8 };
  pid_t pids[COUNT];
  for (int i = 0; i < COUNT; i++)
    {
      pids[i] = start_child (keep_opening, NULL);
    }
  for (int i = 0; i < COUNT; i++)
    {
      CHECK (succeeds (pids[i]));
    }
}

/* Reading and writing */

TEST (reopened, 30, "After the last writer, there can be another one")
{
  make_fifo ();
  int reader = open_fifo (O_RDONLY | O_NONBLOCK);
  /* If there has never been a writer, this isn't the end. */
  CHECK (poll_one (reader, POLLIN, 50) == 0);
  for (int i = 0; i < 10; i++)
    {
      int first = open_fifo (O_WRONLY), second = open_fifo (O_WRONLY);
      CHECK (poll_one (reader, POLLIN, 0) == 0);
      write_char (first, 'a');
      close_fd (first);
      CHECK (readable (reader, 20000));
      CHECK (read_char (reader) == 'a');
      CHECK (poll_one (reader, POLLIN, 20) == 0);
      write_char (second, 'b');
      close_fd (second);
      CHECK (readable (reader, 20000));
      CHECK (read_char (reader) == 'b');
      CHECK (poll_one (reader, POLLIN, -1) != 0);
      CHECK (read_char (reader) == -1);
    }
}

struct record
{
  int writer, number;
  char padding[92];
};

enum { WRITERS = 8, RECORDS = 200 };

static void
write_records (void *writer)
{
  struct record record = { .writer = *(int *) writer };
  int fd = open_fifo (O_WRONLY);
  for (record.number = 0; record.number < RECORDS; record.number++)
    {
      CHECK (write (fd, &record, sizeof record) == sizeof record);
    }
}

TEST (several_writers, 30, "Nothing gets lost if there are several writers")
{
  pid_t pids[WRITERS];
  int next[WRITERS] = { 0 }, count = 0;
  struct record record;
  ssize_t n;

  make_fifo ();
  int reader = open_fifo (O_RDONLY | O_NONBLOCK);
  /* As long as this is open, there is no end of the file. */
  int writer = open_fifo (O_WRONLY);
  set_nonblocking (reader, false);
  for (int i = 0; i < WRITERS; i++)
    {
      pids[i] = start_child (write_records, &i);
    }
  while (count < WRITERS * RECORDS)
    {
      CHECK (read (reader, &record, sizeof record) == sizeof record);
      CHECK (record.writer >= 0 && record.writer < WRITERS);
      CHECK (record.number == next[record.writer]);
      next[record.writer]++;
      count++;
    }
  close_fd (writer);
  while ((n = read (reader, &record, sizeof record)) != 0)
    {
      CHECK (n == -1);
    }
  for (int i = 0; i < WRITERS; i++)
    {
      CHECK (succeeds (pids[i]));
    }
}

/* More than 64, because the list of the writers grows in such steps */
TEST (many_writers, 60, "There can be many writers at the same time")
{
  enum { COUNT = 150 };
  int writers[COUNT];
  bool seen[COUNT] = { false };
  make_fifo ();
  int readers[2] = { open_fifo (O_RDONLY | O_NONBLOCK),
		     open_fifo (O_RDONLY | O_NONBLOCK) };
  for (int i = 0; i < COUNT; i++)
    {
      writers[i] = open_fifo (O_WRONLY);
      write_char (writers[i], i);
    }
  /* The readers have to pass on the list to each other. */
  for (int i = 0; i < COUNT; i++)
    {
      CHECK (readable (readers[i % 2], 20000));
      int c = read_char (readers[i % 2]);
      CHECK (c >= 0 && c < COUNT && !seen[c]);
      seen[c] = true;
    }
}

FIX (full, 30, "poll() and write() know that there is no space")
{
  static char data[30000];
  make_fifo ();
  int fd = open_fifo (O_RDWR | O_NONBLOCK);
  while (write (fd, data, sizeof data) > 0)
    {
    }
  CHECK (errno == EAGAIN);
  CHECK (!writable (fd, 0));
}

/* Several readers */

/* Read a byte whenever this gets one from "ask", and send it to "answer". */
static struct
{
  int fifo[2], ask[2], answer[2];
} turns;

static void
read_when_asked (void *own_descriptor)
{
  int fd = own_descriptor ? open_fifo (O_RDONLY) : turns.fifo[0];
  /* Otherwise there would be no end of the file. */
  close_fd (turns.ask[1]);
  while (read_char (turns.ask[0]) != -1)
    {
      write_char (turns.answer[1], read_char (fd));
    }
}

static void
take_turns (void *own_descriptor)
{
  make_fifo ();
  open_both (turns.fifo);
  CHECK (pipe (turns.ask) == 0 && pipe (turns.answer) == 0);
  pid_t pid = start_child (read_when_asked, own_descriptor);
  for (int i = 0; i < 100; i++)
    {
      write_char (turns.fifo[1], i);
      if (i % 2)
	{
	  CHECK (read_char (turns.fifo[0]) == i);
	}
      else
	{
	  write_char (turns.ask[1], 0);
	  CHECK (read_char (turns.answer[0]) == i);
	}
    }
  close_fd (turns.ask[1]);
  CHECK (succeeds (pid));
}

TEST (turns, 30, "Two processes can take turns at reading")
{
  take_turns ("yes");
}

TEST (turns_after_fork, 30, "A child can read from a FIFO of its parent, too")
{
  take_turns (NULL);
}

enum { OPENED = 255 };

/* Send whatever arrives in the FIFO to the pipe. */
static void
pass_on (void *pipe)
{
  int c, reader = open_fifo (O_RDONLY);
  write_char (*(int *) pipe, OPENED);
  while ((c = read_char (reader)) != -1)
    {
      write_char (*(int *) pipe, c);
    }
}

TEST (several_readers, 30, "Each byte goes to one of several readers")
{
  enum { READERS = 3, COUNT = 250 };
  int results[2];
  pid_t pids[READERS];
  bool seen[COUNT] = { false };

  make_fifo ();
  CHECK (pipe (results) == 0);
  for (int i = 0; i < READERS; i++)
    {
      pids[i] = start_child (pass_on, &results[1]);
    }
  int writer = open_fifo (O_WRONLY);
  for (int i = 0; i < READERS; i++)
    {
      CHECK (read_char (results[0]) == OPENED);
    }
  for (int i = 0; i < COUNT; i++)
    {
      write_char (writer, i);
    }
  for (int i = 0; i < COUNT; i++)
    {
      int c = read_char (results[0]);
      CHECK (c < COUNT && !seen[c]);
      seen[c] = true;
    }
  /* Now all of them wait, and see the end of the file. */
  close_fd (writer);
  for (int i = 0; i < READERS; i++)
    {
      CHECK (succeeds (pids[i]));
    }
}

static void
be_owner (void *ready)
{
  /* On Cygwin, one of the readers owns the FIFO: the last one that called
     read().  There is no writer yet, so that's the end of the file. */
  CHECK (read_char (open_fifo (O_RDONLY | O_NONBLOCK)) == -1);
  write_char (*(int *) ready, 0);
  pause ();
}

TEST (killed_reader, 30, "A reader can go on after another one was killed")
{
  int ready[2];
  make_fifo ();
  CHECK (pipe (ready) == 0);
  pid_t pid = start_child (be_owner, &ready[1]);
  read_char (ready[0]);
  int fds[2];
  open_both (fds);
  write_char (fds[1], 'x');
  CHECK (kill (pid, SIGKILL) == 0);
  CHECK (!succeeds (pid));
  CHECK (readable (fds[0], 20000));
  CHECK (read_char (fds[0]) == 'x');
}

TEST (dup_reader, 30, "A duplicate works after the original was closed")
{
  int fds[2];
  make_fifo ();
  open_both (fds);
  int reader = dup (fds[0]), writer = dup (fds[1]);
  CHECK (reader >= 0 && writer >= 0);
  write_char (fds[1], 'a');
  close_fd (fds[0]);
  close_fd (fds[1]);
  CHECK (read_char (reader) == 'a');
  write_char (writer, 'b');
  CHECK (read_char (reader) == 'b');
  close_fd (writer);
  CHECK (read_char (reader) == -1);
}

TEST (after_exec, 30, "A program can read from a FIFO that it inherits")
{
  int fds[2], result[2];
  make_fifo ();
  open_both (fds);
  CHECK (pipe (result) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      close_fd (fds[1]);
      CHECK (dup2 (fds[0], 0) == 0 && dup2 (result[1], 1) == 1);
      execl ("/bin/sh", "sh", "-c", "read line; echo $line", NULL);
      CHECK (!"reached");
    }
  CHECK (write (fds[1], "x\n", 2) == 2);
  CHECK (read_char (result[0]) == 'x');
  CHECK (succeeds (pid));
}

/* Read from the FIFO while there are many other new files. */
static void
use_pipes (void *reader)
{
  int fds[20][2];
  for (int i = 0; i < 20; i++)
    {
      CHECK (pipe (fds[i]) == 0);
    }
  CHECK (read_char (*(int *) reader) == 'x');
  for (int i = 0; i < 20; i++)
    {
      write_char (fds[i][1], i);
      CHECK (read_char (fds[i][0]) == i);
    }
}

/* On Cygwin, a reader gets a new handle for each writer. */
FIX (kept_after_all, 30, "A child can use a FIFO that had FD_CLOEXEC before")
{
  make_fifo ();
  int reader = open_fifo (O_RDONLY | O_NONBLOCK | O_CLOEXEC);
  CHECK (fcntl (reader, F_SETFD, 0) == 0);
  for (int i = 0; i < 10; i++)
    {
      write_char (open_fifo (O_WRONLY), 'x');
    }
  CHECK (succeeds (start_child (use_pipes, &reader)));
}

#ifdef __CYGWIN__
/* Let a child own the FIFO, open both ends here, and suspend the child, so that
   it doesn't react if another reader wants to be the owner.  Return the child's
   handle. */
static HANDLE
suspend_owner (int fds[2])
{
  int ready[2];
  make_fifo ();
  CHECK (pipe (ready) == 0);
  pid_t pid = start_child (be_owner, &ready[1]);
  read_char (ready[0]);
  open_both (fds);
  sleep_ms (200);
  HANDLE owner = OpenProcess (PROCESS_SUSPEND_RESUME, FALSE,
			      cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid));
  CHECK (owner);
  CHECK (NtSuspendProcess (owner) == 0);
  return owner;
}

/* Check that no thread of a FIFO keeps running. */
static void
check_idle (void)
{
  double begin = cpu_ms ();
  sleep_ms (2000);
  CHECK (cpu_ms () - begin < 200);
}

FIX (pending_owner_closed, 30, "The pending owner of a FIFO can be closed")
{
  int fds[2];
  HANDLE owner = suspend_owner (fds);
  int closing = open_fifo (O_RDONLY | O_NONBLOCK);
  CHECK (poll_one (closing, POLLIN, 0) == 0);
  close_fd (closing);
  check_idle ();

  /* The other reader can become the owner. */
  CHECK (NtResumeProcess (owner) == 0);
  write_char (fds[1], 'x');
  CHECK (readable (fds[0], 20000));
  CHECK (read_char (fds[0]) == 'x');
}

FIX (writer_polled, 30, "Asking a writer for data doesn't disturb readers")
{
  int fds[2];
  HANDLE owner = suspend_owner (fds);
  CHECK (poll_one (fds[0], POLLIN, 0) == 0);
  CHECK (poll_one (fds[1], POLLIN, 0) == 0);
  CHECK (NtResumeProcess (owner) == 0);
  sleep_ms (200);
  check_idle ();
}

FIX (hangup_in_text_mode, 30, "poll() waits for a hangup despite buffered data")
{
  int fds[2];
  char data[2];
  make_fifo ();
  open_both (fds);
  CHECK (setmode (fds[0], O_TEXT) != -1);
  CHECK (write (fds[1], "a\rb", 3) == 3);
  /* To find out if a newline follows, this also reads the 'b'. */
  CHECK (read (fds[0], data, 2) == 2);
  CHECK (poll_one (fds[0], POLLIN, 0) == POLLIN);
  double begin = cpu_ms ();
  CHECK (poll_one (fds[0], 0, 1000) == 0);
  CHECK (cpu_ms () - begin < 100);
  CHECK (read_char (fds[0]) == 'b');
  close_fd (fds[1]);
  CHECK (poll_one (fds[0], 0, -1) == POLLHUP);
}

static int
count_mappings (void)
{
  int lines = 0;
  FILE *maps = fopen ("/proc/self/maps", "r");
  CHECK (maps);
  for (int c; (c = getc (maps)) != EOF;)
    {
      lines += c == '\n';
    }
  fclose (maps);
  return lines;
}

TEST (keeps_nothing, 60, "A FIFO leaves no handles or memory behind")
{
  int handles = 0, mappings = 0;
  make_fifo ();
  for (int i = 0; i < 100; i++)
    {
      int fds[2];
      if (i == 20)
	{
	  handles = count_handles ();
	  mappings = count_mappings ();
	}
      open_both (fds);
      write_char (fds[1], 'x');
      CHECK (readable (fds[0], 20000));
      close_fd (dup (fds[0]));
      close_fd (fds[0]);
      close_fd (fds[1]);
    }
  CHECK (count_handles () < handles + 20);
  CHECK (count_mappings () < mappings + 40);
}
#endif

/* Closing while it's in use */

static int closed_by_handler;

static void
close_in_handler (int sig UNUSED)
{
  CHECK (close (closed_by_handler) == 0);
}

FIX (closed_in_handler, 30, "read() fails if the handler of a signal closes it")
{
  int fds[2];
  char c;
  make_fifo ();
  open_both (fds);
  closed_by_handler = fds[0];
  set_alarm (close_in_handler, SA_RESTART, 100, 0);
  CHECK (read (fds[0], &c, 1) == -1 && errno == EBADF);
}

#ifdef __CYGWIN__
static void *
close_later (void *fd)
{
  sleep_ms (100);
  close_fd (*(int *) fd);
  return NULL;
}

/* On Linux, read() goes on waiting. */
TEST (closed_by_thread, 30, "read() fails if another thread closes the FIFO")
{
  int fds[2];
  char c;
  make_fifo ();
  open_both (fds);
  double begin = now ();
  pthread_t thread = start_thread (close_later, &fds[0]);
  CHECK (read (fds[0], &c, 1) == -1 && errno == EBADF);
  CHECK (had_to_wait (begin));
  CHECK (ends (thread, 20000));
}
#endif

/* What some threads use while the main one closes and opens it */
static struct
{
  int fd;
  volatile bool stop;
} shared;

static void *
keep_reading (void *unused UNUSED)
{
  while (!shared.stop)
    {
      char c;
      CHECK (read (shared.fd, &c, 1) >= 0 || errno == EAGAIN || errno == EBADF);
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

/* Keep closing and opening a FIFO that other threads use, for 2 s. */
static void
close_while_used (int flags)
{
  enum { COUNT = 3 };
  pthread_t threads[COUNT];
  shared.fd = open_fifo (flags | O_NONBLOCK);
  shared.stop = false;
  for (int i = 0; i < COUNT; i++)
    {
      threads[i] = start_thread (i ? keep_polling : keep_reading, NULL);
    }
  for (double end = now () + 2000; now () < end;)
    {
      spin_ms (rand () % 100 / 1e3);
      close_fd (shared.fd);
      CHECK (open_fifo (flags | O_NONBLOCK) == shared.fd);
    }
  shared.stop = true;
  for (int i = 0; i < COUNT; i++)
    {
      CHECK (ends (threads[i], 20000));
    }
}

RARE (closed_while_used, 30, "A FIFO can be closed while threads use it")
{
  make_fifo ();
  close_while_used (O_RDWR);
}

RARE (reader_closed_while_used, 30, "After that, other readers still work")
{
  int fds[2];
  make_fifo ();
  open_both (fds);
  close_while_used (O_RDONLY);
  close_fd (shared.fd);
  write_char (fds[1], 'x');
  CHECK (readable (fds[0], 20000));
  CHECK (read_char (fds[0]) == 'x');
}
