/* A process (or thread) ends while it waits in read() or write() on a pipe.
   Then another process uses the same end of the pipe. */
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static char big[65536];
static int p[2];
static void *reader (void *a) { char c; read (p[0], &c, 1); return 0; }
static void check (const char *what, ssize_t n, int expected)
{
  printf ("%s %s returned %zd, %s; expected %d\n", n == expected ? "ok" : "BUG", what, n, strerror (errno), expected);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int st; char c; pid_t pid;
  /* kill() */
  pipe (p);
  if (!(pid = fork ())) { read (p[0], &c, 1); _exit (0); }
  usleep (500000); kill (pid, SIGTERM); waitpid (pid, &st, 0);
  write (p[1], "abc", 3);
  errno = 0; check ("read() after a reader was killed", read (p[0], &c, 1), 1);
  errno = 0; check ("read() again", read (p[0], &c, 1), 1);
  if (!(pid = fork ())) { alarm (3); _exit (read (p[0], &c, 1) != 1); }
  waitpid (pid, &st, 0);
  printf ("%s then read() in another process %s\n", st ? "BUG" : "ok", st ? "didn't return within 3 s" : "returned 1");
  close (p[0]); close (p[1]);
  /* pthread_cancel() */
  pipe (p);
  pthread_t t; pthread_create (&t, 0, reader, 0);
  usleep (300000); pthread_cancel (t); pthread_join (t, 0);
  write (p[1], "abc", 3);
  errno = 0; check ("read() after a reading thread was cancelled", read (p[0], &c, 1), 1);
  close (p[0]); close (p[1]);
  /* exit() while a thread reads */
  pipe (p);
  if (!(pid = fork ())) { pthread_create (&t, 0, reader, 0); usleep (300000); _exit (0); }
  waitpid (pid, &st, 0);
  write (p[1], "abc", 3);
  errno = 0; check ("read() after a process with a reading thread ended", read (p[0], &c, 1), 1);
  close (p[0]); close (p[1]);
  /* a writer */
  pipe (p);
  fcntl (p[1], F_SETFL, O_NONBLOCK); while (write (p[1], big, 4096) > 0); fcntl (p[1], F_SETFL, 0);
  if (!(pid = fork ())) { write (p[1], big, 4096); _exit (0); }
  usleep (500000); kill (pid, SIGTERM); waitpid (pid, &st, 0);
  read (p[0], big, 65536);
  errno = 0; check ("write() after a writer was killed", write (p[1], "abc", 3), 3);
}
