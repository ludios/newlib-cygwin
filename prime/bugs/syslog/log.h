/* A tiny syslogd at /dev/log, in the program itself.  */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>

static int
start_syslogd (int type)
{
  struct sockaddr_un sun = { .sun_family = AF_UNIX, .sun_path = "/dev/log" };
  mkdir ("/dev", 0755);
  unlink ("/dev/log");
  int fd = socket (AF_UNIX, type | SOCK_CLOEXEC, 0);
  if (fd < 0 || bind (fd, (struct sockaddr *) &sun, sizeof sun))
    {
      printf ("can't bind to /dev/log: %s\n", strerror (errno));
      exit (1);
    }
  if (type == SOCK_STREAM)
    listen (fd, 5);
  return fd;
}

/* The next message, or "(nothing)" after 3 seconds.  */
static char *
next_message (int fd)
{
  static char buf[4][100000];
  static int i;
  char *p = buf[i++ % 4];
  struct timeval tv = { 3, 0 };
  setsockopt (fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  ssize_t n = recv (fd, p, sizeof buf[0] - 1, 0);
  if (n < 0)
    strcpy (p, "(nothing)");
  else
    p[n] = 0;
  return p;
}

/* Runs f in a child process and returns its wait status.  */
static int
in_child (void (*f) (int), int arg)
{
  pid_t pid = fork ();
  if (!pid)
    {
      f (arg);
      _exit (0);
    }
  int st;
  waitpid (pid, &st, 0);
  return st;
}

static const char *
status_text (int st)
{
  static char buf[100];
  if (WIFSIGNALED (st))
    snprintf (buf, sizeof buf, "was killed by signal %d (%s)", WTERMSIG (st), strsignal (WTERMSIG (st)));
  else
    snprintf (buf, sizeof buf, "ended with status %d", WEXITSTATUS (st));
  return buf;
}
