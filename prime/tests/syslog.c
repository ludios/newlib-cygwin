/* syslog.c: test syslog()

   On Linux, the messages would get into the log of the system. */

#include "test.h"

#ifdef __CYGWIN__
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <syslog.h>
#include <wchar.h>

/* Get what is sent to /dev/log, as syslogd does. */
static int
start_syslogd (void)
{
  struct sockaddr_un name = { AF_UNIX, "/dev/log" };
  int fd = socket (AF_UNIX, SOCK_DGRAM, 0);
  CHECK (fd >= 0);
  CHECK (mkdir ("/dev", 0755) == 0 || errno == EEXIST);
  CHECK (unlink (name.sun_path) == 0 || errno == ENOENT);
  CHECK (bind (fd, (struct sockaddr *) &name, sizeof name) == 0);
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
  start_syslogd ();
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
  unlink ("/dev/log");
}

FIX (percent, 10, "syslog() replaces %m, but not in %%m")
{
  int fd = start_syslogd ();
  errno = EBUSY;
  syslog (LOG_INFO, "%d%%max: %m", 90);
  check_message (fd, "<14>90%%max: %s", EBUSY);
  unlink ("/dev/log");
}

FIX (no_descriptor, 10, "syslog() works if all descriptors are in use")
{
  const struct rlimit limit = { 100, 100 };
  int fd = start_syslogd ();
  syslog (LOG_INFO, "first");
  check_message (fd, "<14>first", 0);
  CHECK (setrlimit (RLIMIT_NOFILE, &limit) == 0);
  while (open ("/dev/null", O_RDONLY) >= 0)
    {
    }
  syslog (LOG_ERR, "can't open: %m");
  check_message (fd, "<11>can't open: %s", EMFILE);
  unlink ("/dev/log");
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

  CHECK (unlink ("/dev/log") == 0 || errno == ENOENT);
  openlog (name, 0, LOG_USER);
  syslog (LOG_INFO, "%030d", 1);
  CHECK (wcscmp (last_event (source), start) == 0);
  syslog (LOG_INFO, "%030d%050000d", 1, 2);
  CHECK (wcsncmp (last_event (source), start, wcslen (start)) == 0);
  CHECK (wcslen (last_event (source)) > 30000);
}
#endif
