/* Helpers for the programs in this directory. They compile on Linux, too. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <pthread.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <sys/ioctl.h>

static const char *err (int e) { return e ? strerror (e) : "success"; }

static struct sockaddr_un un (const char *path)
{
  struct sockaddr_un a = { .sun_family = AF_UNIX };
  strncpy (a.sun_path, path, sizeof a.sun_path);
  return a;
}
static int bind_to (int fd, const char *path)
{
  struct sockaddr_un a = un (path);
  return bind (fd, (struct sockaddr *) &a, sizeof a);
}
static int connect_to (int fd, const char *path)
{
  struct sockaddr_un a = un (path);
  return connect (fd, (struct sockaddr *) &a, sizeof a);
}
/* A server that accepts for ever, in a child process */
static pid_t echo_server (const char *path)
{
  unlink (path);
  int s = socket (AF_UNIX, SOCK_STREAM, 0);
  if (bind_to (s, path) || listen (s, 50)) { perror ("server"); exit (2); }
  pid_t pid = fork ();
  if (!pid) for (;;) { int c = accept (s, 0, 0); char b; if (c >= 0) { if (read (c, &b, 1) == 1) write (c, &b, 1); close (c); } }
  close (s);
  return pid;
}
static double now (void)
{
  struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}
#define START() setvbuf (stdout, NULL, _IONBF, 0)
/* Run f in a child.  Return its exit status, or -1 if it still runs after that time. */
static int timed (int (*f) (void), int ms)
{
  pid_t pid = fork (); int st;
  if (!pid) _exit (f ());
  for (double end = now () + ms; now () < end; usleep (20000)) if (waitpid (pid, &st, WNOHANG) == pid) return WIFEXITED (st) ? WEXITSTATUS (st) : 1000 + WTERMSIG (st);
  kill (pid, SIGKILL);
  for (double end = now () + 5000; now () < end; usleep (20000)) if (waitpid (pid, &st, WNOHANG) == pid) return -1;
  printf ("  (SIGKILL doesn't end it within 5 s, either)\n");
  return -1;
}
