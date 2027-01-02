/* What these programs share: a pty, and a way to run something with a time limit */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifdef __CYGWIN__
#include <windows.h>
#include <sys/cygwin.h>
#endif
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <pty.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <termios.h>
#ifdef __CYGWIN__
#include <sys/socket.h>
#include <asm/socket.h>
#endif
#include <time.h>
#include <unistd.h>

static int m = -1, s = -1;

/* Print whether the bug is there. */
static void __attribute__ ((format (printf, 2, 3)))
result (bool bug, const char *format, ...)
{
  va_list ap;
  va_start (ap, format);
  printf (bug ? "BUG: " : "ok: ");
  vprintf (format, ap);
  printf ("\n");
}

static double
now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void
start (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (openpty (&m, &s, NULL, NULL, NULL))
    {
      printf ("openpty: %s\n", strerror (errno));
      exit (2);
    }
}

static void
raw (int min, int time, int lflag)
{
  struct termios t;
  tcgetattr (s, &t);
  cfmakeraw (&t);
  t.c_lflag |= lflag;
  t.c_cc[VMIN] = min;
  t.c_cc[VTIME] = time;
  tcsetattr (s, TCSANOW, &t);
}

static void
on_alarm (int sig)
{
}

/* read() for at most ms milliseconds.  Returns -2 if it was still waiting. */
static int
timed_read (int fd, void *buf, size_t len, int ms)
{
  struct sigaction sa = { .sa_handler = on_alarm };
  struct itimerval it = { { 0, 0 }, { ms / 1000, ms % 1000 * 1000 } }, off = { };
  sigaction (SIGALRM, &sa, NULL);
  setitimer (ITIMER_REAL, &it, NULL);
  errno = 0;
  int n = read (fd, buf, len), e = errno;
  setitimer (ITIMER_REAL, &off, NULL);
  errno = e;
  return n < 0 && e == EINTR ? -2 : n;
}

/* Wait up to ms milliseconds for the end of pid, then kill it.  Returns its status, or -1 if it
   had to be killed. */
static int
wait_ms (pid_t pid, int ms)
{
  int status;
  for (double end = now () + ms; now () < end; usleep (20000))
    if (waitpid (pid, &status, WNOHANG) == pid)
      return status;
  kill (pid, SIGKILL);	/* Might have no effect, so don't wait for it. */
  return -1;
}
