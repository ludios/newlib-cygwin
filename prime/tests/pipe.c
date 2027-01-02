/* pipe.c: write() on a full pipe, which has to wait for the reader, and what
   happens to a pipe if a process or thread ends while it waits */

#include "test.h"

/* More than the pipe and one call of NtWriteFile() on Cygwin have room for */
enum { LENGTH = 300000 };

static char data[LENGTH], received[LENGTH];

/* Each byte depends on its position. */
static void
fill_data (void)
{
  for (int i = 0; i < LENGTH; i++)
    {
      data[i] = i * 2654435761u >> 23;
    }
}

/* Fill a pipe until nothing fits anymore. */
static void
fill (int fd)
{
  char page[PIPE_BUF] = "";
  set_nonblocking (fd, true);
  while (write (fd, page, sizeof page) > 0)
    {
    }
  CHECK (errno == EAGAIN);
  set_nonblocking (fd, false);
}

/*** Signals ***/

/* A reader that gets all data, a few thousand bytes at a time.  The data has to
   be a repetition of the array. */
static void
check_order (void *fd)
{
  size_t position = 0;
  ssize_t count;
  while ((count = read (*(int *) fd, received, 1 + rand () % 30000)) > 0)
    {
      for (ssize_t i = 0; i < count; i++)
	{
	  CHECK (received[i] == data[(position + i) % LENGTH]);
	}
      position += count;
      sleep_ms (1);
    }
  CHECK (count == 0);
}

/* If write() returns less than the reader got, the reader gets bytes twice. */
RARE (interrupted, 60, "an interrupted write() tells how much it has written")
{
  enum { PAIRS = 20 };
  pid_t readers[PAIRS], writers[PAIRS];
  fill_data ();
  for (int i = 0; i < PAIRS; i++)
    {
      int fds[2];
      CHECK (pipe (fds) == 0);
      srand (i);
      CHECK ((writers[i] = fork ()) >= 0);
      if (writers[i] == 0)
	{
	  CHECK (close (fds[0]) == 0);
	  set_alarm (count_signal, 0, 30, 30);
	  size_t position = 0;
	  for (double end = now () + 5000; now () < end; )
	    {
	      ssize_t count = write (fds[1], data + position,
				     LENGTH - position);
	      CHECK (count > 0 || (count == -1 && errno == EINTR));
	      position = (position + (count > 0 ? count : 0)) % LENGTH;
	    }
	  CHECK (signals > 0);
	  _exit (0);
	}
      CHECK (close (fds[1]) == 0);
      readers[i] = start_child (check_order, &fds[0]);
      CHECK (close (fds[0]) == 0);
    }
  for (int i = 0; i < PAIRS; i++)
    {
      CHECK (succeeds (readers[i]));
      CHECK (succeeds (writers[i]));
    }
}

static void
read_slowly (void *fd)
{
  char c;
  for (double end = now () + 1500; now () < end; )
    {
      CHECK (read (*(int *) fd, &c, 1) == 1);
      sleep_ms (1);
    }
  pause ();
}

FIX (slow_reader, 20, "a signal ends write() while another process reads")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  pid_t pid = start_child (read_slowly, &fds[0]);
  set_alarm (count_signal, 0, 300, 300);
  double begin = now ();
  ssize_t count = write (fds[1], data, LENGTH);
  CHECK (count > 0 && count < LENGTH);
  CHECK (now () - begin < 1400);
  CHECK (kill (pid, SIGKILL) == 0);
}

static void
read_sometimes (void *fd)
{
  for (;;)
    {
      CHECK (read (*(int *) fd, received, 30000) > 0);
      sleep_ms (1000);
    }
}

static void
write_forever (void *fd)
{
  for (;;)
    {
      CHECK (write (*(int *) fd, data, LENGTH) > 0);
    }
}

RARE (nonblocking_writer, 20, "a nonblocking write() doesn't wait for others")
{
  char name[40];
  int fds[2];
  CHECK (pipe (fds) == 0);
  start_child (read_sometimes, &fds[0]);
  start_child (write_forever, &fds[1]);
  /* On Linux, processes that share a descriptor also share O_NONBLOCK. */
  snprintf (name, sizeof name, "/proc/self/fd/%d", fds[1]);
  int fd = open (name, O_WRONLY);
  CHECK (fd >= 0 && fcntl (fd, F_SETFL, O_NONBLOCK) == 0);
  for (double end = now () + 3000, begin; (begin = now ()) < end;)
    {
      write (fd, "x", 1);
      CHECK (now () - begin < 600);
    }
}

static void
write_record (void *fd)
{
  CHECK (write (*(int *) fd, "record", 6) == 6);
}

/* On Cygwin, the write() that it left went on, and nobody else could write. */
FIX (jump_out, 20, "a signal handler can leave write() with siglongjmp()")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  fill (fds[1]);
  if (sigsetjmp (jump_target, 1) == 0)
    {
      set_alarm (jump, 0, 300, 300);
      write (fds[1], "lost", 4);
      CHECK (!"write() doesn't return");
    }
  stop_alarm ();
  set_nonblocking (fds[0], true);
  while (read (fds[0], received, sizeof received) > 0)
    {
    }
  pid_t pid = start_child (write_record, &fds[1]);
  CHECK (readable (fds[0], 5000));
  CHECK (read (fds[0], received, sizeof received) == 6);
  CHECK (succeeds (pid));
}

/*** What has to go on working ***/

enum { WRITERS = 4, RECORDS = 300 };

/* Each one writes another letter. */
static char writer = 'a';

static void
write_records (void *arg)
{
  int *fd = arg;
  char record[PIPE_BUF];
  srand (getpid ());
  for (int i = 0; i < RECORDS; i++)
    {
      int length = i % 2 ? PIPE_BUF : 3 + rand () % (PIPE_BUF - 3);
      memset (record, writer, length);
      memcpy (record, &length, 2);
      CHECK (write (*fd, record, length) == length);
    }
}

static void
read_all (int fd, void *buffer, size_t length)
{
  for (size_t done = 0; done < length; )
    {
      ssize_t count = read (fd, (char *) buffer + done, length - done);
      CHECK (count > 0);
      done += count;
    }
}

TEST (several_writers, 60, "data of up to PIPE_BUF bytes stays together")
{
  int fds[2];
  pid_t pids[WRITERS];
  CHECK (pipe (fds) == 0);
  for (int i = 0; i < WRITERS; i++)
    {
      pids[i] = start_child (write_records, &fds[1]);
      writer++;
    }
  for (int i = 0; i < WRITERS * RECORDS; i++)
    {
      uint16_t length;
      char record[PIPE_BUF];
      read_all (fds[0], &length, 2);
      CHECK (length >= 3 && length <= PIPE_BUF);
      read_all (fds[0], record, length - 2);
      for (int j = 1; j < length - 2; j++)
	{
	  CHECK (record[j] == record[0]);
	}
    }
  for (int i = 0; i < WRITERS; i++)
    {
      CHECK (succeeds (pids[i]));
    }
}

static void
close_later (void *arg)
{
  int *fds = arg;
  CHECK (close (fds[1]) == 0);
  sleep_ms (300);
  CHECK (read (fds[0], received, 1000) == 1000);
  sleep_ms (300);
}

TEST (reader_ends, 20, "write() fails with EPIPE if the reader ends meanwhile")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  pid_t pid = start_child (close_later, fds);
  CHECK (close (fds[0]) == 0);
  handle_signal (SIGPIPE, count_signal, 0);
  CHECK (write (fds[1], data, LENGTH) > 0 || errno == EPIPE);
  CHECK (write (fds[1], data, LENGTH) == -1 && errno == EPIPE);
  CHECK (signals > 0 && succeeds (pid));
}

TEST (restarted, 20, "write() goes on after a signal with SA_RESTART")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  fill (fds[1]);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (close (fds[1]) == 0);
      sleep_ms (500);
      while (read (fds[0], received, PIPE_BUF) > 0)
	{
	}
      _exit (0);
    }
  set_alarm (count_signal, SA_RESTART, 50, 50);
  CHECK (write (fds[1], data, PIPE_BUF) == PIPE_BUF);
  CHECK (signals > 0);
  CHECK (close (fds[1]) == 0);
  CHECK (succeeds (pid));
}

#ifdef __CYGWIN__
extern int _pipe (int fds[2], unsigned int size, int mode);

static void
write_data (void *fd)
{
  CHECK (write (*(int *) fd, data, PIPE_BUF) == PIPE_BUF);
  CHECK (write (*(int *) fd, data + PIPE_BUF, 10) == 10);
}

TEST (small, 20, "write() works with a pipe smaller than PIPE_BUF")
{
  int fds[2];
  fill_data ();
  CHECK (_pipe (fds, 1000, O_BINARY) == 0);
  pid_t pid = start_child (write_data, &fds[1]);
  read_all (fds[0], received, PIPE_BUF + 10);
  CHECK (memcmp (received, data, PIPE_BUF + 10) == 0);
  CHECK (succeeds (pid));
}
#endif

static void *
write_all (void *fd)
{
  write (*(int *) fd, data, LENGTH);
  return NULL;
}

TEST (cancelled, 20, "pthread_cancel() ends write()")
{
  int fds[2];
  void *result;
  CHECK (pipe (fds) == 0);
  fill (fds[1]);
  pthread_t thread = start_thread (write_all, &fds[1]);
  sleep_ms (300);
  CHECK (pthread_cancel (thread) == 0);
  CHECK (pthread_join (thread, &result) == 0 && result == PTHREAD_CANCELED);
  /* Now others can write. */
  pid_t pid = start_child (write_record, &fds[1]);
  CHECK (close (fds[1]) == 0);
  while (read (fds[0], received, sizeof received) > 0)
    {
    }
  CHECK (succeeds (pid));
}

/*** Who ends while waiting ***/

static void
read_byte (void *fd)
{
  CHECK (read (*(int *) fd, received, 1) == 1);
}

static void *
read_byte_in_thread (void *fd)
{
  read_byte (fd);
  return NULL;
}

/* This process and another one can read and write a byte. */
static void
check_usable (int fds[2])
{
  for (int i = 0; i < 2; i++)
    {
      CHECK (write (fds[1], "ab", 2) == 2);
      read_byte (&fds[0]);
      CHECK (succeeds (start_child (read_byte, &fds[0])));
    }
}

/* For example: (echo a; sleep 3; echo b) | (timeout 1 cat; cat) */
FIX (killed, 20, "others can use a pipe after a process that waited is killed")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  pid_t pid = start_child (read_byte, &fds[0]);
  sleep_ms (200);
  CHECK (kill (pid, SIGKILL) == 0 && !succeeds (pid));
  check_usable (fds);

  fill (fds[1]);
  pid = start_child (write_record, &fds[1]);
  sleep_ms (200);
  CHECK (kill (pid, SIGKILL) == 0 && !succeeds (pid));
  set_nonblocking (fds[0], true);
  while (read (fds[0], received, sizeof received) > 0)
    {
    }
  CHECK (errno == EAGAIN);
  set_nonblocking (fds[0], false);
  check_usable (fds);
}

FIX (cancelled_reader, 20, "others can use a pipe after read() is cancelled")
{
  int fds[2];
  void *result;
  CHECK (pipe (fds) == 0);
  pthread_t thread = start_thread (read_byte_in_thread, &fds[0]);
  sleep_ms (200);
  CHECK (pthread_cancel (thread) == 0);
  CHECK (pthread_join (thread, &result) == 0 && result == PTHREAD_CANCELED);
  check_usable (fds);
}
