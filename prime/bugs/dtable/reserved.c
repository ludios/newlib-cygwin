/* While a thread waits in open(), its descriptor is reserved.  A child process that is started
   meanwhile keeps the reservation forever, so it can never use that descriptor.
   Linux frees it in dup_fd() (fs/file.c). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
extern char **environ;

static void *reader (void *x)
{
  int fd = open ("reserved.fifo", O_RDONLY);	/* Waits for a writer */
  return NULL;
}
static void check (const char *how, int expected)
{
  int fd = open ("/dev/null", O_RDONLY);
  errno = 0;
  int r = dup2 (0, expected), e = errno;
  printf ("%s: after %s, open () returns %d, dup2 (0, %d) returns %d (%s), expected %d, %d\n", fd == expected && r == expected ? "ok" : "BUG", how, fd, expected, r, strerror (e), expected, expected);
}
int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c > 1) { check ("posix_spawn ()", atoi (v[1])); return 0; }
  unlink ("reserved.fifo");
  mkfifo ("reserved.fifo", 0600);
  int next = dup (0);
  close (next);
  pthread_t t;
  pthread_create (&t, NULL, reader, NULL);
  sleep (1);
  pid_t p = fork ();
  int st;
  if (!p) { check ("fork ()", next); _exit (0); }
  waitpid (p, &st, 0);
  char arg[10]; sprintf (arg, "%d", next);
  char *args[] = { v[0], arg, NULL };
  posix_spawn (&p, v[0], NULL, NULL, args, environ);
  waitpid (p, &st, 0);
  close (open ("reserved.fifo", O_WRONLY));
  pthread_join (t, NULL);
  unlink ("reserved.fifo");
  return 0;
}
