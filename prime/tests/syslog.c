/* syslog.c: test syslog()

   On Linux, the messages would get into the log of the system. */

#include "test.h"

#ifdef __CYGWIN__
#include <malloc.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <syslog.h>
#include <wchar.h>

/* Delete what start_syslogd() has made.  If /dev/log is something else, syslogd
   may be running, so leave it alone. */
static void
remove_log (void)
{
  struct stat st;
  if (lstat ("/dev/log", &st) == 0)
    {
      if (!S_ISLNK (st.st_mode))
	{
	  SKIP ("there is a /dev/log");
	}
      CHECK (unlink ("/dev/log") == 0);
    }
}

/* Get what is sent to /dev/log, as syslogd does.  It's a symbolic link to a
   socket in the current directory, so that remove_log() knows it. */
static int
start_syslogd (int type)
{
  struct sockaddr_un name = { AF_UNIX, "log" };
  char path[PATH_MAX];
  int fd = socket (AF_UNIX, type, 0);
  CHECK (fd >= 0);
  CHECK (unlink ("log") == 0 || errno == ENOENT);
  CHECK (bind (fd, (struct sockaddr *) &name, sizeof name) == 0);
  CHECK (type == SOCK_DGRAM || listen (fd, 5) == 0);
  remove_log ();
  CHECK (mkdir ("/dev", 0755) == 0 || errno == EEXIST);
  CHECK (realpath ("log", path) && symlink (path, "/dev/log") == 0);
  return fd;
}

/* Check what syslogd gets next.  error: what is in the place of %s */
static void
check_message (int fd, const char *format, int error)
{
  char expected[200], message[200];
  snprintf (expected, sizeof expected, format, strerror (error));
  CHECK (readable (fd, 10000));
  CHECK (recv (fd, message, sizeof message, 0) > 0);
  CHECK (strcmp (message, expected) == 0);
}

static void *
log_text (void *size)
{
  char *text = malloc ((size_t) size + 1);
  CHECK (text);
  memset (text, 'x', (size_t) size);
  text[(size_t) size] = 0;
  syslog (LOG_INFO, "%s", text);
  syslog (LOG_INFO, text);
  return NULL;
}

FIX (long_message, 30, "syslog() copes with messages larger than the stack")
{
  int errors = dup (2), copy = open ("copy", O_RDWR | O_CREAT, 0600);
  pthread_attr_t attributes;
  pthread_t thread;
  struct stat st;

  CHECK (errors >= 0 && copy >= 0);
  CHECK (pthread_attr_init (&attributes) == 0);
  CHECK (pthread_attr_setstacksize (&attributes, 65536) == 0);
  start_syslogd (SOCK_DGRAM);
  /* With LOG_PERROR, syslog() also writes to descriptor 2. */
  openlog ("test", LOG_PERROR, LOG_USER);
  CHECK (dup2 (copy, 2) == 2);
  log_text ((void *) 3000000);
  CHECK (pthread_create (&thread, &attributes, log_text, (void *) 100000) == 0);
  CHECK (pthread_join (thread, NULL) == 0);
  CHECK (dup2 (errors, 2) == 2);
  CHECK (fstat (copy, &st) == 0);
  /* Each begins with "test: " and ends with a newline. */
  CHECK (st.st_size == 2 * (3000000 + 7) + 2 * (100000 + 7));
  remove_log ();
}

FIX (percent, 10, "syslog() replaces %m, but not in %%m")
{
  int fd = start_syslogd (SOCK_DGRAM);
  errno = EBUSY;
  syslog (LOG_INFO, "%d%%max: %m", 90);
  check_message (fd, "<14>90%%max: %s", EBUSY);
  remove_log ();
}

FIX (no_descriptor, 10, "syslog() works if all descriptors are in use")
{
  const struct rlimit limit = { 100, 100 };
  int fd = start_syslogd (SOCK_DGRAM);
  syslog (LOG_INFO, "first");
  check_message (fd, "<14>first", 0);
  CHECK (setrlimit (RLIMIT_NOFILE, &limit) == 0);
  while (open ("/dev/null", O_RDONLY) >= 0)
    {
    }
  syslog (LOG_ERR, "can't open: %m");
  check_message (fd, "<11>can't open: %s", EMFILE);
  remove_log ();
}

FIX (late_start, 10, "syslog() finds a syslogd that starts later")
{
  remove_log ();
  errno = EBUSY;
  syslog (LOG_INFO, "nobody gets this");
  CHECK (errno == EBUSY);
  int fd = start_syslogd (SOCK_DGRAM);
  syslog (LOG_INFO, "first");
  check_message (fd, "<14>first", 0);
  remove_log ();
}

static void *
log_forever (void *text)
{
  for (;;)
    {
      syslog (LOG_INFO, "%s", (char *) text);
      sleep_ms (strlen (text) < 1000 ? 10 : 0);
    }
  return NULL;
}

FIX (restart, 20, "a restart of syslogd doesn't end the program with SIGPIPE")
{
  for (int i = 0; i < 3; i++)
    {
      int fd = start_syslogd (SOCK_STREAM);
      if (i == 0)
	{
	  start_thread (log_forever, "text");
	}
      int client = accept (fd, NULL, NULL);
      check_message (client, "<14>text", 0);
      CHECK (close (client) == 0 && close (fd) == 0);
      sleep_ms (i * 100);
    }
  remove_log ();
}

static void *
open_forever (void *name)
{
  for (;;)
    {
      openlog ("a", 0, LOG_USER);
      openlog (name, 0, LOG_USER);
    }
  return NULL;
}

RARE (two_names, 20, "syslog() copes with openlog() in another thread")
{
  char name[3000];
  int fd = start_syslogd (SOCK_DGRAM);
  memset (name, 'n', sizeof name - 1);
  name[sizeof name - 1] = 0;
  start_thread (open_forever, name);
  for (double end = now () + 2000; now () < end;)
    {
      char message[4000];
      syslog (LOG_INFO, "hello");
      CHECK (readable (fd, 10000));
      ssize_t received = recv (fd, message, sizeof message, 0);
      CHECK (received > 0);
      size_t length = strnlen (message, received);
      CHECK (length == strlen ("<14>hello")
	     || length == strlen ("<14>a: hello")
	     || length == strlen ("<14>: hello") + strlen (name));
    }
  remove_log ();
}

static void
close_all (int first)
{
  for (int i = first; i < first + 10; i++)
    {
      close (i);
    }
}

FIX (closed_descriptors, 10, "syslog() copes with a program that closes them")
{
  struct stat st;
  int fd = start_syslogd (SOCK_DGRAM), next = dup (0), file = -1;
  syslog (LOG_INFO, "first");
  check_message (fd, "<14>first", 0);

  close_all (next);
  syslog (LOG_INFO, "second");
  check_message (fd, "<14>second", 0);

  close_all (next);
  for (int i = 0; i < 5; i++)
    {
      file = open ("file", O_RDWR | O_CREAT, 0600);
      CHECK (file == next + i);
    }
  syslog (LOG_INFO, "third");
  check_message (fd, "<14>third", 0);
  CHECK (fstat (file, &st) == 0 && st.st_size == 0);
  for (int i = 0; i < 5; i++)
    {
      CHECK (close (next + i) == 0);
    }
  remove_log ();
}

static void *
read_all (void *fd)
{
  char buffer[65536];
  while (read (*(int *) fd, buffer, sizeof buffer) > 0)
    {
    }
  return NULL;
}

FIX (cancel, 20, "syslog() doesn't hang after pthread_cancel() in another")
{
  static char text[20000];
  memset (text, 'x', sizeof text - 1);
  int fd = start_syslogd (SOCK_STREAM);
  pthread_t thread = start_thread (log_forever, text);
  int client = accept (fd, NULL, NULL);
  CHECK (client >= 0);
  sleep_ms (1000);		/* Now it waits, because nobody reads. */
  CHECK (pthread_cancel (thread) == 0);
  CHECK (ends (thread, 5000));
  start_thread (read_all, &client);
  syslog (LOG_INFO, "last");
  remove_log ();
}

static DWORD WINAPI
log_lines (void *unused UNUSED)
{
  for (int i = 0; i < 100; i++)
    {
      syslog (LOG_INFO, "%010000d", 1);
    }
  return 0;
}

TEST (windows_thread, 20, "threads made with CreateThread() can use it, too")
{
  start_syslogd (SOCK_DGRAM);
  syslog (LOG_INFO, "first");
  int before = mallinfo ().uordblks;
  for (int i = 0; i < 2; i++)
    {
      HANDLE thread = CreateThread (NULL, 0, log_lines, NULL, 0, NULL);
      CHECK (thread && WaitForSingleObject (thread, 9000) == WAIT_OBJECT_0);
    }
  CHECK (mallinfo ().uordblks - before < 100000);
  remove_log ();
}

/* Get the text of the last event that a source has logged, or "". */
static const wchar_t *
last_event (const wchar_t *source)
{
  static char events[0x7ffff];	/* ReadEventLogW() doesn't allow more. */
  HANDLE log = OpenEventLogW (NULL, L"Application");
  DWORD size, needed;
  CHECK (log);
  CHECK (ReadEventLogW (log, (EVENTLOG_SEQUENTIAL_READ
			      | EVENTLOG_BACKWARDS_READ),
			0, events, sizeof events, &size, &needed));
  CHECK (CloseEventLog (log));
  for (DWORD at = 0; at < size; )
    {
      const EVENTLOGRECORD *event = (void *) (events + at);
      if (wcscmp ((const wchar_t *) (event + 1), source) == 0)
	{
	  return (const wchar_t *) (events + at + event->StringOffset);
	}
      at += event->Length;
    }
  return L"";
}

FIX (event_log, 10, "without syslogd, syslog() cuts off a long message")
{
  char name[20];
  wchar_t source[20], start[60];
  snprintf (name, sizeof name, "test%d", getpid ());
  swprintf (source, 20, L"%s", name);
  swprintf (start, 60, L"%s: %030d", name, 1);

  remove_log ();
  openlog (name, 0, LOG_USER);
  syslog (LOG_INFO, "%030d", 1);
  CHECK (wcscmp (last_event (source), start) == 0);
  syslog (LOG_INFO, "%030d%050000d", 1, 2);
  CHECK (wcsncmp (last_event (source), start, wcslen (start)) == 0);
  CHECK (wcslen (last_event (source)) > 30000);
}
#endif
