/* streams.c: Do streams (FILE) work: those with functions of the program, those
   in memory, and what fwrite() and getline() do with any of them?  */

#include "test.h"
#include <locale.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <wchar.h>

/* Return whether a file has these contents. */
static bool
file_is (const char *name, const char *contents)
{
  char data[200];
  int fd = open (name, O_RDONLY);
  CHECK (fd >= 0);
  ssize_t n = read (fd, data, sizeof data);
  close (fd);
  return n == (ssize_t) strlen (contents) && memcmp (data, contents, n) == 0;
}

/* Streams of fopencookie() */

/* What these functions work with.  Each of them counts its calls. */
struct cookie
{
  char data[100];
  off_t position, size;
  int reads, writes, seeks, closes;
  int error;		/* if it isn't 0, the seek function fails with it */
  bool no_current;	/* the seek function doesn't know SEEK_CUR */
  int copy;		/* a descriptor to write everything to, or 0 */
  FILE *copy_stream;	/* the same with a stream */
  int wait, tell;	/* descriptors: see wait_here() */
};

/* If cookie->wait isn't 0, tell somebody that this function was called, and
   wait until that descriptor is readable. */
static void
wait_here (struct cookie *cookie)
{
  if (cookie->wait)
    {
      CHECK (write (cookie->tell, "x", 1) == 1);
      CHECK (readable (cookie->wait, -1));
    }
}

static ssize_t
read_cookie (void *arg, char *data, size_t size)
{
  struct cookie *cookie = arg;
  size_t left = cookie->size - cookie->position;
  cookie->reads++;
  wait_here (cookie);
  size = size < left ? size : left;
  memcpy (data, cookie->data + cookie->position, size);
  cookie->position += size;
  return size;
}

static ssize_t
write_cookie (void *arg, const char *data, size_t size)
{
  struct cookie *cookie = arg;
  cookie->writes++;
  wait_here (cookie);
  if (cookie->copy)
    {
      CHECK (write (cookie->copy, data, size) == (ssize_t) size);
    }
  if (cookie->copy_stream)
    {
      CHECK (fwrite (data, 1, size, cookie->copy_stream) == size);
    }
  CHECK (cookie->position + size <= sizeof cookie->data);
  memcpy (cookie->data + cookie->position, data, size);
  cookie->position += size;
  if (cookie->size < cookie->position)
    {
      cookie->size = cookie->position;
    }
  return size;
}

static int
seek_cookie (void *arg, loff_t *offset, int whence)
{
  struct cookie *cookie = arg;
  cookie->seeks++;
  if (cookie->error || (cookie->no_current && whence == SEEK_CUR))
    {
      errno = cookie->error ? cookie->error : ENOSYS;
      return -1;
    }
  *offset += whence == SEEK_SET ? 0
	     : whence == SEEK_CUR ? cookie->position : cookie->size;
  cookie->position = *offset;
  return 0;
}

static int
close_cookie (void *arg)
{
  struct cookie *cookie = arg;
  cookie->closes++;
  wait_here (cookie);
  return 0;
}

static FILE *
open_cookie (struct cookie *cookie, const char *mode)
{
  cookie_io_functions_t functions = { read_cookie, write_cookie, seek_cookie,
				      close_cookie };
  FILE *f = fopencookie (cookie, mode, functions);
  CHECK (f);
  return f;
}

/* Make a cookie whose functions wait.  Return a descriptor that is readable
   once one of them does, and another one to let it go on with. */
static void
make_wait (struct cookie *cookie, int *waiting, int *go_on)
{
  int fds[4];
  CHECK (pipe (fds) == 0 && pipe (fds + 2) == 0);
  *waiting = fds[0];
  cookie->tell = fds[1];
  cookie->wait = fds[2];
  *go_on = fds[3];
}

TEST (cookie, 10, "fopencookie() calls the functions when it should")
{
  struct cookie cookie = {};
  char line[20];
  FILE *f = open_cookie (&cookie, "w+");
  CHECK (fputs ("one\ntwo\n", f) >= 0 && cookie.writes == 0);
  CHECK (fflush (f) == 0 && cookie.writes == 1 && cookie.size == 8);
  CHECK (fseek (f, 4, SEEK_SET) == 0 && ftell (f) == 4);
  CHECK (fgets (line, sizeof line, f) && strcmp (line, "two\n") == 0);
  CHECK (getc (f) == EOF && feof (f) && !ferror (f));
  CHECK (fseek (f, -8, SEEK_END) == 0 && fputs ("ONE", f) >= 0);
  CHECK (fclose (f) == 0 && cookie.closes == 1);
  CHECK (cookie.size == 8 && memcmp (cookie.data, "ONE\ntwo\n", 8) == 0);

  f = open_cookie (&cookie, "w");
  CHECK (setvbuf (f, NULL, _IONBF, 0) == 0);
  cookie.writes = 0;
  CHECK (putc ('x', f) == 'x' && cookie.writes == 1);
  CHECK (fclose (f) == 0 && cookie.closes == 2);
}

FIX (flush_all, 10, "fflush(NULL) flushes streams without a file, too")
{
  struct cookie cookie = {};
  char data[10];
  FILE *f = open_cookie (&cookie, "w"), *f2 = fmemopen (data, 10, "w");
  CHECK (fputs ("one", f) >= 0 && fputs ("two", f2) >= 0);
  CHECK (fflush (NULL) == 0);
  CHECK (cookie.writes == 1 && cookie.size == 3);
  CHECK (strcmp (data, "two") == 0);
  CHECK (fflush (NULL) == 0 && cookie.writes == 1 && cookie.closes == 0);
}

static void *
write_one (void *cookie)
{
  CHECK (fputs ("one", open_cookie (cookie, "w")) >= 0);
  return NULL;
}

FIX (flush_other_thread, 10, "fflush(NULL) flushes streams of other threads")
{
  struct cookie cookie = {};
  CHECK (ends (start_thread (write_one, &cookie), 5000));
  CHECK (fflush (NULL) == 0 && cookie.size == 3);
}

FIX (flush_stacked, 10, "fflush(NULL) flushes streams that write to others")
{
  struct cookie cookies[3] = {};
  FILE *f = open_cookie (&cookies[0], "w");
  for (int i = 1; i < 3; i++)
    {
      cookies[i].copy_stream = f;
      f = open_cookie (&cookies[i], "w");
    }
  CHECK (fputs ("one", f) >= 0 && fflush (NULL) == 0);
  CHECK (cookies[0].size == 3 && cookies[0].writes == 1);
}

static void
exit_with_data (void *arg)
{
  static struct cookie cookies[2];
  FILE *f = fopen ("stream", "w"), *f2 = open_cookie (&cookies[0], "w");
  cookies[0].copy = open ("descriptor", O_WRONLY | O_CREAT, 0600);
  cookies[0].copy_stream = f;
  CHECK (f && cookies[0].copy > 0);
  CHECK (fputs ("one ", f) >= 0 && fputs ("two", f2) >= 0);
  if (arg)
    {
      exit (0);
    }
}

FIX (flush_at_exit, 10, "exit() writes what is left in a cookie stream")
{
  CHECK (succeeds (start_child (exit_with_data, "")));
  CHECK (file_is ("descriptor", "two"));
  /* The function wrote to another stream, so that has to be flushed later. */
  CHECK (file_is ("stream", "one two"));
}

TEST (no_flush_at_uexit, 10, "_exit() writes nothing")
{
  CHECK (succeeds (start_child (exit_with_data, NULL)));
  CHECK (file_is ("descriptor", "") && file_is ("stream", ""));
}

FIX (seek_fails, 10, "fseek() and ftell() fail if the seek function does")
{
  static const int errors[] = { ESPIPE, EINVAL, EIO, ENOSYS };
  for (int i = 0; i < 4; i++)
    {
      struct cookie cookie = { .data = "0123456789", .size = 10,
			       .error = errors[i] };
      FILE *f = open_cookie (&cookie, "r");
      CHECK (getc (f) == '0');
      errno = 0;
      CHECK (fseek (f, 5, SEEK_SET) == -1 && errno == errors[i]);
      errno = 0;
      CHECK (fseek (f, 0, SEEK_END) == -1 && errno == errors[i]);
      errno = 0;
      CHECK (ftell (f) == -1 && errno == errors[i]);
      CHECK (getc (f) == '1');
      /* What was read ahead isn't lost. */
      fflush (f);
      CHECK (getc (f) == '2');
      CHECK (fclose (f) == 0);
    }
}

TEST (seek_absolute, 10, "fseek(..., SEEK_SET) doesn't need SEEK_CUR")
{
  struct cookie cookie = { .data = "0123456789", .size = 10,
			   .no_current = true };
  FILE *f = open_cookie (&cookie, "r");
  CHECK (getc (f) == '0' && fseek (f, 5, SEEK_SET) == 0 && getc (f) == '5');
  CHECK (fseek (f, -1, SEEK_END) == 0 && getc (f) == '9');
  CHECK (ungetc ('x', f) == 'x');
  rewind (f);
  CHECK (getc (f) == '0' && !ferror (f));
}

FIX (keeps_errno, 10, "What works with a cookie stream doesn't clear errno")
{
  struct cookie cookie = {};
  FILE *f = open_cookie (&cookie, "w+");
  errno = ENOENT;
  CHECK (fputs ("one", f) >= 0 && fflush (f) == 0 && errno == ENOENT);
  CHECK (fseek (f, 0, SEEK_SET) == 0 && errno == ENOENT);
  CHECK (getc (f) == 'o' && errno == ENOENT);
  CHECK (ftell (f) == 1 && errno == ENOENT);
  CHECK (fclose (f) == 0 && errno == ENOENT);
}

FIX (no_descriptor, 10, "fileno() fails with EBADF for a stream without a file")
{
  struct cookie cookie = {};
  FILE *f = open_cookie (&cookie, "r"), *f2 = fmemopen (NULL, 10, "w+");
  errno = 0;
  CHECK (fileno (f) == -1 && errno == EBADF);
  errno = 0;
  CHECK (fileno_unlocked (f) == -1 && errno == EBADF);
  errno = 0;
  CHECK (fileno (f2) == -1 && errno == EBADF);
  CHECK (fileno (stdin) == 0);
}

#ifdef __CYGWIN__
static int
write_funopen (void *cookie, const char *data, size_t size)
{
  return write_cookie (cookie, data, size);
}

FIX (funopen, 10, "Streams of funopen() behave like that, too")
{
  struct cookie cookie = {};
  FILE *f = funopen (&cookie, NULL, write_funopen, NULL, close_cookie);
  CHECK (f && fputs ("one", f) >= 0);
  errno = ENOENT;
  CHECK (fflush (NULL) == 0 && cookie.size == 3 && errno == ENOENT);
  CHECK (fileno (f) == -1 && errno == EBADF);
  CHECK (fclose (f) == 0 && cookie.closes == 1);
}
#endif

/* Locks */

static void *
open_and_close (void *arg UNUSED)
{
  struct cookie cookie = {};
  FILE *f = fopen ("file", "w"), *f2 = open_cookie (&cookie, "w");
  CHECK (f && fputs ("one", f) >= 0 && fputs ("two", f2) >= 0);
  CHECK (fclose (f) == 0 && fclose (f2) == 0);
  return NULL;
}

static void *
close_stream (void *f)
{
  CHECK (fclose (f) == 0);
  return NULL;
}

FIX (close_waits, 30, "Others can use streams while a close function waits")
{
  struct cookie cookie = {};
  int waiting, go_on;
  FILE *f = open_cookie (&cookie, "w");
  make_wait (&cookie, &waiting, &go_on);
  pthread_t closer = start_thread (close_stream, f);
  CHECK (readable (waiting, 20000));
  pthread_t other = start_thread (open_and_close, NULL);
  CHECK (ends (other, 5000));
  CHECK (write (go_on, "x", 1) == 1 && ends (closer, 20000));
}

static void *
read_char (void *f)
{
  CHECK (getc (f) == 'a');
  return NULL;
}

static void *
write_line (void *f)
{
  CHECK (fputs ("line\n", f) >= 0);
  return NULL;
}

/* Start two threads that wait in the read and the write function. */
static void
start_waiting (void)
{
  static struct cookie cookies[2] = { { .data = "a", .size = 1 } };
  FILE *f = open_cookie (&cookies[0], "r");
  FILE *f2 = open_cookie (&cookies[1], "w");
  int waiting, go_on;
  CHECK (setvbuf (f2, NULL, _IOLBF, BUFSIZ) == 0);
  make_wait (&cookies[0], &waiting, &go_on);
  start_thread (read_char, f);
  CHECK (readable (waiting, 20000));
  make_wait (&cookies[1], &waiting, &go_on);
  start_thread (write_line, f2);
  CHECK (readable (waiting, 20000));
}

TEST (fork_doesnt_wait, 30, "fork() doesn't wait for a function of a stream")
{
  start_waiting ();
  pid_t pid = fork ();
  if (pid == 0)
    {
      open_and_close (NULL);
      _exit (0);
    }
  CHECK (succeeds (pid));
}

#ifdef __CYGWIN__
static void
exit_while_waiting (void *arg UNUSED)
{
  start_waiting ();
  CHECK (fflush (NULL) == 0);
  exit (0);
}

/* With glibc, both of them wait. */
TEST (exit_doesnt_wait, 30, "exit() and fflush(NULL) don't, either")
{
  CHECK (succeeds (start_child (exit_while_waiting, NULL)));
}

/* Exit while another thread waits in fclose() until a pipe has space. */
static void
exit_while_closing (void *arg UNUSED)
{
  static struct cookie cookie;
  static char data[1 << 20];
  int fds[2];
  CHECK (pipe (fds) == 0);
  FILE *f = fdopen (fds[1], "w"), *f2 = open_cookie (&cookie, "w");
  CHECK (f && setvbuf (f, NULL, _IOFBF, sizeof data) == 0);
  CHECK (fwrite (data, 1, sizeof data - 1, f) == sizeof data - 1);
  start_thread (close_stream, f);
  while (ftrylockfile (f) == 0)
    {
      funlockfile (f);
      sleep_ms (1);
    }
  cookie.copy = open ("descriptor", O_WRONLY | O_CREAT, 0600);
  CHECK (fputs ("one", f2) >= 0);
  exit (0);
}

FIX (exit_while_closing, 30, "exit() doesn't wait for fclose()")
{
  CHECK (succeeds (start_child (exit_while_closing, NULL)));
  CHECK (file_is ("descriptor", "one"));
}
#endif

/* Opening the FIFO waits until a signal interrupts it. */
static void *
reopen_fifo (void *f)
{
  CHECK (!freopen ("fifo", "r", f) && errno == EINTR);
  return NULL;
}

static void *
fork_child (void *arg UNUSED)
{
  pid_t pid = fork ();
  if (pid == 0)
    {
      _exit (0);
    }
  CHECK (succeeds (pid));
  return NULL;
}

FIX (reopen_fails, 30, "fork() during a freopen() that fails doesn't hang")
{
  FILE *f = fopen ("file", "w");
  CHECK (f && mkfifo ("fifo", 0600) == 0);
  handle_signal (SIGUSR1, count_signal, 0);
  pthread_t reopener = start_thread (reopen_fifo, f);
  sleep_ms (100);
  pthread_t forker = start_thread (fork_child, NULL);
  sleep_ms (100);
  CHECK (pthread_kill (reopener, SIGUSR1) == 0);
  CHECK (ends (reopener, 10000) && ends (forker, 10000));
  CHECK (fopen ("file", "r"));
}

/* Open streams whose data is on the stack of this thread. */
static void *
keep_streams (void *fds)
{
  struct cookie cookie = {};
  char data[10];
  FILE *f = open_cookie (&cookie, "w"), *f2 = fmemopen (data, 10, "w");
  CHECK (f2 && fputs ("one", f) >= 0 && fputs ("two", f2) >= 0);
  CHECK (write (((int *) fds)[1], "x", 1) == 1);
  pause ();
  return NULL;
}

/* On Cygwin, the child doesn't have the stack of that thread. */
TEST (exit_after_fork, 30, "A child can exit if another thread had streams")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  start_thread (keep_streams, fds);
  CHECK (readable (fds[0], 20000));
  pid_t pid = fork ();
  if (pid == 0)
    {
      CHECK (fflush (NULL) == 0);
      exit (0);
    }
  CHECK (succeeds (pid));
}

/* Read a line from a stream, when it has one. */
static void *
read_line (void *f)
{
  char line[10];
  CHECK (fgets (line, sizeof line, f) && strcmp (line, "line\n") == 0);
  return NULL;
}

FIX (fork_while_reading, 10, "fork() doesn't wait for a thread in fgets()")
{
  int fds[2];
  CHECK (pipe (fds) == 0);
  FILE *f = fdopen (fds[0], "r");
  pthread_t reader = start_thread (read_line, f);
  while (ftrylockfile (f) == 0)
    {
      funlockfile (f);
      sleep_ms (1);
    }
  pid_t pid = fork ();
  if (pid == 0)
    {
      CHECK (ftrylockfile (f) == 0);
      open_and_close (NULL);
      exit (0);
    }
  CHECK (succeeds (pid));
  CHECK (ftrylockfile (f) != 0);
  CHECK (write (fds[1], "line\n", 5) == 5);
  CHECK (ends (reader, 5000));
}

static volatile bool stop;

/* Write to a file all the time. */
static void *
write_lines (void *f)
{
  while (!stop)
    {
      CHECK (fprintf (f, "%s %d\n", "line", 1) == 7);
    }
  return NULL;
}

TEST (fork_while_writing, 30, "A child can exit while threads write to a file")
{
  pthread_t threads[3];
  FILE *f = fopen ("/dev/null", "w");
  CHECK (f);
  for (int i = 0; i < 3; i++)
    {
      threads[i] = start_thread (write_lines, f);
    }
  for (double end = now () + 1000; now () < end; )
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  stop = true;
	  CHECK (fprintf (f, "%s %d\n", "line", 1) == 7 && fclose (f) == 0);
	  exit (0);
	}
      CHECK (succeeds (pid));
    }
  stop = true;
  for (int i = 0; i < 3; i++)
    {
      CHECK (ends (threads[i], 10000));
    }
}

/* Write 0, 1, 2 etc. to a file, each in a line of 8 bytes. */
static void *
write_numbers (void *f)
{
  for (int i = 0; !stop; i++)
    {
      CHECK (fprintf (f, "%07d\n", i) == 8);
    }
  return NULL;
}

/* Check that a child of fork() has a consistent copy of the stream. */
static void
check_copy (FILE *f)
{
  char text[BUFSIZ + 1] = "";
  int copy = open ("copy", O_RDWR | O_CREAT | O_TRUNC, 0600), last = -1;
  CHECK (dup2 (copy, fileno (f)) >= 0 && fflush (f) == 0);
  CHECK (pread (copy, text, BUFSIZ, 0) >= 0);
  for (char *line = strchr (text, '\n'); line && strlen (line) > 8; line += 8)
    {
      int number = atoi (line + 1);
      CHECK (line[8] == '\n' && (last == -1 || number == last + 1));
      last = number;
    }
}

TEST (fork_while_writing_numbers, 30, "A child doesn't get half of a change")
{
  FILE *f = fopen ("numbers", "w");
  CHECK (f);
  pthread_t thread = start_thread (write_numbers, f);
  for (double end = now () + 2000; now () < end; )
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  check_copy (f);
	  _exit (0);
	}
      CHECK (succeeds (pid));
    }
  stop = true;
  CHECK (ends (thread, 10000));
}

/* Open and close streams all the time. */
static void *
use_streams (void *arg UNUSED)
{
  while (!stop)
    {
      struct cookie cookie = {};
      char *data;
      size_t size;
      FILE *f = open_cookie (&cookie, "w"), *f2 = open_memstream (&data, &size);
      CHECK (f2 && fputs ("one\n", f) >= 0 && fputs ("three\n", f2) >= 0);
      CHECK (fclose (f) == 0 && cookie.closes == 1 && cookie.size == 4);
      CHECK (fclose (f2) == 0 && size == 6);
      free (data);
    }
  return NULL;
}

TEST (threads, 60, "Threads can use streams, fork() and flush all at once")
{
  pthread_t threads[4];
  for (int i = 0; i < 4; i++)
    {
      threads[i] = start_thread (use_streams, NULL);
    }
  for (double end = now () + 500; now () < end; )
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  open_and_close (NULL);
	  exit (0);
	}
      CHECK (succeeds (pid));
      for (int i = 0; i < 100; i++)
	{
	  CHECK (fflush (NULL) == 0);
	}
    }
  stop = true;
  for (int i = 0; i < 4; i++)
    {
      CHECK (ends (threads[i], 20000));
    }
}

/* fmemopen() */

/* Open a buffer, write a string at an offset, and close the stream again.
   Return whether the buffer then has the expected contents. */
static bool
overwrite (const char *before, const char *mode, long offset,
	   const char *string, const char *after)
{
  char data[11] = "";
  strcpy (data, before);
  FILE *f = fmemopen (data, 10, mode);
  CHECK (f);
  if (*mode == 'w')
    {
      CHECK (fputs (before, f) >= 0);
    }
  CHECK (fseek (f, offset, SEEK_SET) == 0);
  CHECK (fputs (string, f) >= 0 && fclose (f) == 0);
  return strcmp (data, after) == 0;
}

TEST (fmemopen, 10, "fmemopen() reads and writes a buffer")
{
  char data[11] = "0123456789", line[20];
  FILE *f = fmemopen (data, 10, "r");
  CHECK (fseek (f, -3, SEEK_END) == 0 && ftell (f) == 7);
  CHECK (fgets (line, sizeof line, f) && strcmp (line, "789") == 0);
  CHECK (getc (f) == EOF && feof (f) && fclose (f) == 0);

  f = fmemopen (data, 10, "w");
  CHECK (fputs ("abc", f) >= 0 && fflush (f) == 0 && ftell (f) == 3);
  CHECK (memcmp (data, "abc\000456789", 10) == 0);
  CHECK (fseek (f, 6, SEEK_SET) == 0 && putc ('x', f) == 'x');
  CHECK (fclose (f) == 0 && memcmp (data + 6, "x\0" "89", 4) == 0);

  CHECK (overwrite ("abcdef", "r+", 2, "XY", "abXYef"));
  CHECK (overwrite ("abcdef", "w+", 2, "XY", "abXYef"));
  CHECK (overwrite ("abcdef", "a+", 2, "XY", "abcdefXY"));
  CHECK (overwrite ("abcdef", "w", 6, "XY", "abcdefXY"));

  f = fmemopen (NULL, 10, "w+");
  CHECK (f && fputs ("abc", f) >= 0);
  rewind (f);
  CHECK (fgets (line, sizeof line, f) && strcmp (line, "abc") == 0);
  CHECK (fclose (f) == 0);
}

FIX (fmemopen_overwrite, 10, "fmemopen() keeps what follows a write or a seek")
{
  CHECK (overwrite ("abcdef", "w", 0, "XY", "XYcdef"));
  CHECK (overwrite ("abcdef", "w", 2, "", "abcdef"));
  CHECK (overwrite ("abcdef", "a", 2, "XY", "abcdefXY"));
}

FIX (fmemopen_full, 10, "Writing at the end of the buffer of fmemopen() fails")
{
  static const char *const modes[] = { "w", "w+" };
  for (int i = 0; i < 2; i++)
    {
      char data[] = "0123456789abcdef";
      FILE *f = fmemopen (data, 10, modes[i]);
      CHECK (fputs ("abc", f) >= 0 && fseek (f, 10, SEEK_SET) == 0);
      errno = 0;
      CHECK (putc ('x', f) == 'x' && fflush (f) == EOF && errno == ENOSPC);
      /* The contents still end after "abc". */
      CHECK (fseek (f, 0, SEEK_END) == 0 && ftell (f) == 3);
      CHECK (memcmp (data, "abc\000456789abcdef", 17) == 0);
    }
}

FIX (fmemopen_huge, 10, "fmemopen() can't allocate a buffer of SIZE_MAX bytes")
{
  volatile size_t size = SIZE_MAX;
  CHECK (!fmemopen (NULL, size, "w+") && errno == ENOMEM);
}

/* open_memstream() and open_wmemstream() */

TEST (memstream, 10, "open_memstream() stores what is written")
{
  char *data = NULL;
  size_t size = 0;
  FILE *f = open_memstream (&data, &size);
  CHECK (f && fputs ("hello", f) >= 0 && fflush (f) == 0);
  CHECK (size == 5 && strcmp (data, "hello") == 0 && ftell (f) == 5);
  /* The gap after a seek is filled. */
  CHECK (fseek (f, 7, SEEK_SET) == 0 && putc ('x', f) == 'x');
  CHECK (fflush (f) == 0 && size == 8 && memcmp (data, "hello\0\0x", 9) == 0);
  CHECK (fseek (f, 0, SEEK_SET) == 0);
  for (int i = 0; i < 100000; i++)
    {
      CHECK (fprintf (f, "%07d\n", i) == 8);
    }
  CHECK (fflush (f) == 0 && size == 800000 && strlen (data) == size);
  CHECK (memcmp (data + 799992, "0099999\n", 8) == 0);
  /* fclose() ends the string at the current position. */
  CHECK (fseek (f, 7, SEEK_SET) == 0 && fclose (f) == 0);
  CHECK (size == 7 && strcmp (data, "0000000") == 0);
  free (data);
}

FIX (memstream_seek, 10, "A seek doesn't change the string that fflush() gave")
{
  char *data;
  size_t size;
  FILE *f = open_memstream (&data, &size);
  CHECK (fputs ("hello", f) >= 0 && fflush (f) == 0);
  rewind (f);
  CHECK (size == 5 && strcmp (data, "hello") == 0);
  /* The next fflush() does, even without any data. */
  CHECK (fflush (f) == 0 && size == 0 && strcmp (data, "hello") == 0);
  CHECK (putc ('j', f) == 'j' && fflush (f) == 0);
  CHECK (size == 1 && strcmp (data, "jello") == 0);
  CHECK (fclose (f) == 0 && size == 1 && strcmp (data, "j") == 0);
  free (data);
}

/* Fill the free memory of the heap, so that a missing terminator shows. */
static void
fill_heap (void)
{
  char *blocks[100];
  for (int i = 0; i < 100; i++)
    {
      CHECK ((blocks[i] = malloc (i * 20)));
      memset (blocks[i], 'x', i * 20);
    }
  for (int i = 0; i < 100; i++)
    {
      free (blocks[i]);
    }
}

FIX (wmemstream, 10, "open_wmemstream() stores wide characters")
{
  static const char *const locales[] = { "C", "C.UTF-8" };
  for (int i = 0; i < 2; i++)
    {
      wchar_t *data;
      size_t size;
      CHECK (setlocale (LC_ALL, locales[i]));
      fill_heap ();
      FILE *f = open_wmemstream (&data, &size);
      CHECK (f && fwide (f, 0) > 0);
      CHECK (fputws (L"ab\u20ac", f) >= 0 && fwprintf (f, L"%d", 42) == 2);
      CHECK (fputwc (0xe9, f) == 0xe9 && ftell (f) == 6);
      CHECK (fflush (f) == 0 && size == 6);
      CHECK (wcscmp (data, L"ab\u20ac42\u00e9") == 0);

      CHECK (fseek (f, 2, SEEK_SET) == 0 && size == 6);
      CHECK (fflush (f) == 0 && size == 2);
      CHECK (fputwc (L'c', f) == L'c' && fflush (f) == 0 && size == 3);
      CHECK (wcscmp (data, L"abc42\u00e9") == 0);

      CHECK (fseek (f, 8, SEEK_SET) == 0 && ftell (f) == 8);
      CHECK (fputws (L"\U0001f600", f) >= 0 && fclose (f) == 0);
      CHECK (size == 8 + wcslen (L"\U0001f600"));
      CHECK (wmemcmp (data, L"abc42\u00e9\0\0\U0001f600", size + 1) == 0);
      free (data);
    }
}

/* fwrite() */

FIX (write_nothing, 10, "fwrite() with a size of 0 returns 0 and does nothing")
{
  volatile size_t zero = 0;
  FILE *f = fopen ("file", "w");
  CHECK (f && fwrite ("abc", zero, 3, f) == 0);
  CHECK (fwrite ("abc", 3, zero, f) == 0);
  CHECK (fwrite_unlocked ("abc", zero, 3, f) == 0);
  /* The stream still has no orientation. */
  CHECK (fwide (f, 0) == 0);
  CHECK (fwrite ("abc", 3, 1, f) == 1 && fclose (f) == 0);
  CHECK (file_is ("file", "abc"));
}

/* "t" makes this a text file on Cygwin, where "\n" becomes "\r\n".  The '\r'
   doesn't fit into the buffer any more. */
FIX (write_text_fails, 10, "fwrite() notices if a '\\r' can't be written")
{
  FILE *f = fopen ("/dev/full", "wt");
  char buffer[16];
  CHECK (f && setvbuf (f, buffer, _IOFBF, sizeof buffer) == 0);
  CHECK (fwrite ("0123456789abcdef\n", 1, 17, f) < 17 && ferror (f));
}

#ifdef __CYGWIN__
TEST (write_text, 10, "Text files have \"\\r\\n\" at the end of a line")
{
  FILE *f = fopen ("file", "wt");
  CHECK (f && fwrite ("a\nb\n", 1, 4, f) == 4 && putc ('\n', f) == '\n');
  CHECK (fclose (f) == 0 && file_is ("file", "a\r\nb\r\n\r\n"));
  f = fopen ("file", "wt");
  CHECK (f && fputws (L"a\nb\n", f) >= 0 && fputwc (L'\n', f) == L'\n');
  CHECK (fclose (f) == 0 && file_is ("file", "a\r\nb\r\n\r\n"));
}
#endif

FIX (huge_buffer, 10, "fwrite() works after setvbuf() with a size of 4 GiB")
{
  static char buffer[BUFSIZ];
  FILE *f = fopen ("file", "w");
  CHECK (f);
  /* It may refuse that, or not. */
  setvbuf (f, buffer, _IOFBF, (size_t) 1 << 32);
  CHECK (fwrite ("abc", 1, 3, f) == 3 && fclose (f) == 0);
  CHECK (file_is ("file", "abc"));
}

static size_t written;

static ssize_t
count_written (void *cookie UNUSED, const char *data UNUSED, size_t size)
{
  written += size;
  return size;
}

/* This is the same file again and again, so it needs little memory. */
FIX (huge_line, 20, "fwrite() can write a line of 4 GiB to a line buffer")
{
  size_t part = (size_t) 64 << 20, size = (size_t) 1 << 32;
  cookie_io_functions_t functions = { .write = count_written };
  FILE *f = fopencookie (NULL, "w", functions);
  int fd = open ("file", O_RDWR | O_CREAT, 0600);
  CHECK (fd >= 0 && ftruncate (fd, part) == 0);
  char *data = mmap (NULL, size, PROT_NONE,
		     MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  CHECK (data != MAP_FAILED && munmap (data, size) == 0);
  for (size_t i = 0; i < size; i += part)
    {
      CHECK (mmap (data + i, part, PROT_READ, MAP_SHARED | MAP_FIXED, fd, 0)
	     == data + i);
    }
  CHECK (setvbuf (f, NULL, _IOLBF, 1 << 20) == 0);
  CHECK (fwrite (data, 1, size - 1, f) == size - 1);
  CHECK (fclose (f) == 0 && written == size - 1);
}

/* getline() */

TEST (getline, 10, "getline() reads lines of any length")
{
  char *line = NULL;
  size_t size = 0;
  FILE *f = tmpfile ();
  CHECK (f);
  for (int i = 0; i < 1000; i++)
    {
      CHECK (fprintf (f, "%*d\n", i + 1, i) >= 0);
    }
  CHECK (fputs ("end", f) >= 0);
  rewind (f);
  for (int i = 0; i < 1000; i++)
    {
      CHECK (getline (&line, &size, f) == i + 2);
      CHECK (atoi (line) == i && line[strlen (line) - 1] == '\n');
    }
  CHECK (getline (&line, &size, f) == 3 && strcmp (line, "end") == 0);
  CHECK (getline (&line, &size, f) == -1 && feof (f) && !ferror (f));
  free (line);
}

FIX (getline_no_memory, 30, "getline() fails if it can't enlarge the buffer")
{
  char *line = NULL;
  size_t size = 0;
  struct rlimit limit = { 60 << 20, 60 << 20 };
  FILE *f = fopen ("/dev/zero", "r");
  CHECK (f && setrlimit (RLIMIT_AS, &limit) == 0);
  CHECK (getline (&line, &size, f) == -1 && errno == ENOMEM && ferror (f));
}
