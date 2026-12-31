/* streams.c: Do streams (FILE) work: those with functions of the program, those
   in memory, and what fwrite() and getline() do with any of them?  */

#include "test.h"

/* Streams of fopencookie() */

/* What these functions work with.  Each of them counts its calls. */
struct cookie
{
  char data[100];
  off_t position, size;
  int reads, writes, seeks, closes;
  int error;		/* if it isn't 0, the seek function fails with it */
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
  if (cookie->error)
    {
      errno = cookie->error;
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
