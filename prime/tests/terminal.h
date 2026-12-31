/* terminal.h: what the tests of pseudo terminals share */

#ifdef __CYGWIN__
#define _GNU_SOURCE
#include <windows.h>	/* before <sys/cygwin.h>, for struct external_pinfo */
#endif
#include "test.h"
#ifdef __CYGWIN__
#include <winternl.h>
#endif
#include <pty.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <termios.h>
#include <wchar.h>

/* The pseudo terminal of a test */
static int master = -1, slave = -1;

/* If tcflow() has stopped the input of a pty, an official DLL also stops that
   of the next one with the same number.  Don't let one test break others.  In
   3.6.12, this fails, but there, nothing stops the input, either. */
static inline void
allow_input (int fd UNUSED)
{
#ifdef __CYGWIN__
  tcflow (fd, TCION);
#endif
}

static inline void
open_pty (void)
{
  CHECK (openpty (&master, &slave, NULL, NULL, NULL) == 0);
  allow_input (slave);
}

/* Turn off echo, line editing, signals, etc. */
static inline void
make_raw (void)
{
  struct termios t;
  CHECK (tcgetattr (slave, &t) == 0);
  cfmakeraw (&t);
  CHECK (tcsetattr (slave, TCSANOW, &t) == 0);
}

static inline void
open_raw_pty (void)
{
  open_pty ();
  make_raw ();
}

/* Run a program on a new pty, as the leader of a new session.  In the program,
   the slave is also standard input, output, and error. */
static inline pid_t
start_on_pty (void (*program) (void))
{
  pid_t pid = forkpty (&master, NULL, NULL, NULL);
  CHECK (pid >= 0);
  if (pid == 0)
    {
      slave = 0;
      allow_input (slave);
      program ();
      _exit (0);
    }
  return pid;
}

/* Send keys to the terminal, as if somebody had typed them. */
static inline void
type (const char *keys)
{
  ssize_t length = strlen (keys);
  CHECK (write (master, keys, length) == length);
}

/* Read as many bytes as there are in text, and check that they are the same. */
static inline void
check_read (int fd, const char *text)
{
  for (; *text; text++)
    {
      char c;
      CHECK (readable (fd, 10000));
      CHECK (read (fd, &c, 1) == 1);
      CHECK (c == *text);
    }
}

/* Wait until a process has ended, and return whether this signal ended it. */
static inline bool
ended_by (pid_t pid, int signal)
{
  int status;
  CHECK (waitpid (pid, &status, 0) == pid);
  return WIFSIGNALED (status) && WTERMSIG (status) == signal;
}

static inline void *
read_key (void *unused UNUSED)
{
  char c;
  CHECK (read (slave, &c, 1) == 1 && c == 'k');
  return NULL;
}

/* Cancel a thread which waits for a key. */
static inline void
cancel_read (void)
{
  pthread_t thread = start_thread (read_key, NULL);
  sleep_ms (200);
  CHECK (pthread_cancel (thread) == 0);
  CHECK (ends (thread, 10000));
}

/* Find out how long this thread doesn't run, although it never waits. */
static inline void *
measure_gaps (void *gaps)
{
  double time = now ();
  for (double end = time + 300; time < end; )
    {
      double last = time;
      time = now ();
      if (time - last > 1)
	{
	  *(double *) gaps += time - last;
	}
    }
  return NULL;
}

/* Return whether there is so much to do for this machine, or for the one that
   it is a virtual machine on, that nobody can tell how fast something is. */
static inline bool
is_busy (void)
{
  int count = sysconf (_SC_NPROCESSORS_ONLN);
  pthread_t threads[count];
  double gaps[count], sum = 0;

  for (int i = 0; i < count; i++)
    {
      gaps[i] = 0;
      threads[i] = start_thread (measure_gaps, &gaps[i]);
    }
  for (int i = 0; i < count; i++)
    {
      CHECK (ends (threads[i], 60000));
      sum += gaps[i];
    }
  return sum / count > 60;
}

/* Like CHECK, for how fast something is, or how much CPU time it takes */
#define CHECK_SPEED(condition) \
  do \
    { \
      if (!(condition) && is_busy ()) \
	{ \
	  SKIP ("this machine is too busy"); \
	} \
      CHECK (condition); \
    } \
  while (0)

#ifdef __CYGWIN__
NTSTATUS NTAPI NtOpenEvent (HANDLE *, ACCESS_MASK, OBJECT_ATTRIBUTES *);
NTSTATUS NTAPI NtOpenMutant (HANDLE *, ACCESS_MASK, OBJECT_ATTRIBUTES *);

/* Open an event or a mutex that all processes on a pty share.  Return NULL if
   it doesn't exist.
   open: NtOpenEvent or NtOpenMutant
   name: see winsup/cygwin/local_includes/tty.h */
static inline HANDLE
open_shared (typeof (NtOpenEvent) *open, const char *name, int pty)
{
  wchar_t key[100], path[300];
  UNICODE_STRING string;
  OBJECT_ATTRIBUTES attributes;
  HANDLE handle;

  CHECK (cygwin_internal (CW_GET_INSTKEY, key) == 0);
  swprintf (path, 300, L"\\BaseNamedObjects\\cygwin1S5-%ls\\%s.%d", key, name,
	    pty);
  RtlInitUnicodeString (&string, path);
  InitializeObjectAttributes (&attributes, &string, 0, NULL, NULL);
  return open (&handle, MAXIMUM_ALLOWED, &attributes) == 0 ? handle : NULL;
}

/* Return the number of the pty with this master. */
static inline int
pty_number (int fd)
{
  int number;
  CHECK (sscanf (ptsname (fd), "/dev/pty%d", &number) == 1);
  return number;
}
#endif
